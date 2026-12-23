// HUD 2's contact list (h2_kinds.h's list kind): its header and filter tabs, a row a contact with its meters, its fire mark and
// its flash. What the panels share: h2_panels_kit.h.
#include "h2_panels_kit.h"
#include "h2_winkit.h" // (HandLight; h2_plate.h kPlateHandRim)
#include "h2_barlook.h" // (what its rows' lines wear: each ship's own equipment's pictures)
#include "h2_buttons.h"
#include "h2_iconcell.h" // (the game's colour pulse of a button under the pointer: the one part every tab row draws it by)
#include "h2_lb.h" // the LB layer's face in the list's header (unit 11)
#include "h2_sense.h" // the sensor-range cue: the list's one row, bare
#include "h2_sphere.h" // the threat scope in the list's panel (ScopeHigh)
#include "h2_edges.h" // (ListRoom: what its column leaves it)
#include "h2_allies.h" // the allies at its foot: how many have a row
#include "ui/ease.h" // (Glide: StepLetters)
#include "../reticle_view.h" // (RimStrength: the one curve from what a hit took to how strong it shows)

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

namespace h2
{
using namespace panelkit;
// a list's name in the lines it asks of `room` px at `px` (at most `most`, 0: all it asks)
std::vector<std::wstring> NameLines(Painter& p, const std::wstring& name, float px, float room, float rest, int most = 0);

// ---- the contact list (px4_panels.cpp List). By the panels' spacing: the header row (the targets key's chip, TARGETS,
// the hostile count's tablet, on one middle), then a row per contact, each as high as the held row's marks (its letters'
// capital and kListMarkOut over and under it: r10's bars round LEINENBACH), the marks' column and the range's column inside
// the content's ends; under each row's words its contact's shield and hull, the shield's above, each the whole row's width in
// cells as low as their ships' pictures allow (the maintainer, 10 Dec: "They don't need to be very thick", his pick "Under"; decided list.meters)
namespace
{
constexpr int kListMost = 16; // (rows at most, the allies' with them, whatever the look's: the arrays' size)
// WHAT IT LISTS: the model's contacts (the enemies and the picked filter's), or, awake in calm flight, what is in our weapons' range
// (h2_wake.h: which rows, and that none changes under the pointer). In a fight the contacts always
const std::vector<Contact>& RowsFrom(const Model& m) { return CalmWakes(m) ? m.awake.rows : m.contacts; }
// a row over the foot whatever the foot's room: no ally's (what the foot's rows and the column's budget are settled by: PlanRows, ListTallest)
bool Above(const Model& m, const Contact& r) { return Listed(r) && !IsAlly(m, r.id); }
bool Same(const Fact<uint32_t>& a, const Fact<uint32_t>& b) { return a.Has() && b.Has() && a.v == b.v; }
// the foot as the rows over it are chosen (PlanRows)
struct Foot
{
    int rows = 0;       // (at most kAllyRowsMost)
    bool none = false;  // no ally over it, one with a row there or not
    bool lifts = false; // its last row is the held target's, an ally farther down its order with no row over it
};
// the allies with a row at the foot into `idx`: the foot's own order (h2_allies.h)
void AllyOrder(const Model& m, const Foot& foot, int* idx)
{
    for (int i = 0; i < foot.rows; ++i)
        idx[i] = i;
    for (int i = foot.rows; foot.lifts && foot.rows > 0 && i < static_cast<int>(m.allies.size()); ++i)
        if (Same(m.allies[static_cast<size_t>(i)].id, m.target.id))
            idx[foot.rows - 1] = i;
}
// a row over the foot: an ally stands once, at the foot, and one the foot has no row for as any contact the picked filter lists (no
// function of the original game is lost: every one is listed, and clicked)
bool AboveFoot(const Model& m, const Contact& r, const Foot& foot)
{
    if (foot.none)
        return Above(m, r);
    int at[kAllyRowsMost] = {};
    AllyOrder(m, foot, at);
    return Listed(r) && std::none_of(at, at + foot.rows, [&](int i) { return Same(m.allies[static_cast<size_t>(i)].id, r.id); });
}
// WHO MUST HAVE A ROW: the held target (0), then whoever attacks the player (1: firing at us or hitting us, its hold with it);
// the rest (2) take the rows left
int RowRank(const ElementOut& e, const Contact& r, const Fact<uint32_t>& target, double now);
// the contact list's rows of `all` (ListFrom, RowsFrom) over the foot's `foot` (AboveFoot), at most `most` of them: who must have one first,
// then the first of the rest; they stand in the installed game's own order (Contact::place; the maintainer, 23 Dec 2026: "Like the
// currently installed game acts"), so NEXT / PREVIOUS TARGET step down the rows as they are seen. An ally among them has no claim as the held target: a click on his row
// changes no row, and an enemy never gives him his (with no row here the foot lifts him: PlanRows)
int ListOrder(const Model& m, const ElementOut& e, const std::vector<Contact>& all, const Foot& foot, int most, int* idx)
{
    const Fact<uint32_t>& target = m.target.id;
    const double now = m.given.t;
    constexpr int kAll = 128;
    struct At
    {
        int i, rank, place;
    } at[kAll];
    int k = 0;
    for (int i = 0; i < static_cast<int>(all.size()) && k < kAll; ++i)
        if (const Contact& r = all[static_cast<size_t>(i)]; AboveFoot(m, r, foot))
            at[k] = {i, RowRank(e, r, IsAlly(m, r.id) ? Fact<uint32_t>() : target, now), k}, ++k;
    std::stable_sort(at, at + k, [&](const At& a, const At& b) {
        const Fact<int>&pa = all[static_cast<size_t>(a.i)].place, &pb = all[static_cast<size_t>(b.i)].place;
        if (pa.Has() != pb.Has())
            return pa.Has();
        return pa.Has() && pa.v < pb.v;
    });
    for (int i = 0; i < k; ++i)
        at[i].place = i;
    const int shown = std::max(0, std::min({k, most, kListMost}));
    if (shown < k)
    {
        std::stable_sort(at, at + k, [](const At& a, const At& b) { return a.rank < b.rank; });
        std::sort(at, at + shown, [](const At& a, const At& b) { return a.place < b.place; });
    }
    for (int i = 0; i < shown; ++i)
        idx[i] = at[i].i;
    return shown;
}
constexpr float kListMarkOut = 3, kListTitle = 22, kListRow = 24;
// THE ALLIES AT ITS FOOT (the maintainer, 22 Dec, OW 2665): a line, their heading - ALLIES, and how many fight, as the list's own header
// says how many are hostile - and a row each, made as every row over it, but in the range's place whom he fights, in the hostiles' colour
// behind a small chevron, where his name leaves that name its whole room (kFoe: its size, u)
constexpr float kAllyTitle = 19, kFoe = 20, kFoeMark = 5;
std::wstring AlliesWord(const Model& m) { return std::to_wstring(m.allies.size()) + L" FIGHTING"; } // (all who fight, a row or none)
// (A ROW AS TIGHT AS ITS PICTURES ALLOW, so the list holds as many ships as with thin lines and the chat under the Neural Net keeps
// its lines (OW 2226, 2296): a meter's height, u in whole base px, kMeterLeast at least - 6, 6, 8 at the HUD's three sizes; at 5 px a
// ring is a dot (the bench, 19 Dec) -; the clear over it and between a row's two, base px; the gap to the next row's name, u: 2, 2, 3 - a
// px more takes a line of the chat at Normal with eight ships listed)
constexpr float kMeterU = 7, kMeterLeast = 6, kMeterAir = 1, kRowGapU = 2.8f;
// THE NAMES' ROOM (the maintainer 18 Dec, OW 2128-2130: "Grow with names, to that cap"): the list as wide as the longest name
// listed asks, never under kListLeastName's row nor over its cap; a name past the cap goes on under itself. The cap is the layout's, any panel's one rule (Row::cap, h2_panels_kit.h RowMost; layout.tsv: the room beside the
// arch at 5:4, the narrowest screen). The least: the shortest two-word pilot's name in the footage
// (research\evidence\npc_ai_2026-11-04 tracks, 31 names: "Ralph Lee", "Toby Faye")
constexpr const wchar_t* kListLeastName = L"Ralph Lee";
// EVERY NAME WHOLE (the maintainer, OW 2226: names "properly and fully"; OW 2271: "names whole as drawn in form 6"): a name past
// the room its row's one line gives it goes on under it, at the row's own size - as many lines as it asks, so its row alone is
// that much taller, the meters under its last line. Never cut, never smaller, at any HUD size
// (what gives way to very long names: GivesOf)
struct Gives
{
    bool foot = false, tabs = false;
    float px = 0, over = 0; // that smaller size (0: none); what the three names' further lines ask then (px)
};
// The list's rows this frame: its contact rows, the allies' under them, and each row's lines, the allies' after the contacts' (MeasureList,
// PlanRows)
struct RowsPlan
{
    int n = 0, allies = 0;
    Foot foot;       // ... as the contacts' were chosen over it (its rows: `allies`)
    bool head = false; // the allies' heading stands though none of them has a row
    float extra = 0; // what the allies over the foot add to its height (px)
    int most = 0; // its hard cap in one-line rows (CapRows; said in the report, PaintList)
    bool lesser[kListMost] = {}; // a row's name in the smaller letters (Gives::px): one that asks more lines than one in its own (not `small`: a Windows macro)
    Gives gives;           // ... and what gave way to its names, found once for `givesKey`
    uint64_t givesKey = 0;
    int lines[kListMost] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
};
struct ListRows
{
    OneBase base; // its screen's one base (h2_onebase.h)
    Cap title, st, row, held;
    float chipH = 0, ext = 0, headH = 0, rowH = 0;
    float H = 0;
    bool bare = false; // (the sensor-range cue's B, ElementOut::bare: no panel, no header - its one row alone)
    float lineH = 0;            // the words' line at a row's top (its middle: the words')
    float barH = 0, barGap = 0; // a meter's height, the room between a row's two
    float drawnH = 0, drawnGap = 0; // ... as drawn, whole screen px
    float barDrop = 0;          // the shield meter's top under the capital's foot (its descenders and 1 base px)
    float drawnTop = 0, drawnFoot = 0; // the names' capitals' top and descenders' foot from their line's top, as drawn (px)
    float rowGap = 0;           // between two contacts' rows: a meter's foot to the next name's capital
    float icon = 0, nameX = 0;  // the icon's side, the names' column from the content's left end (px)
    Cap tab;                    // the filter tabs' names' capital (ListTabs)
    float tabH = 0, tabIcon = 0, tabPx = 0; // their row under the header (0: none), an icon's side, a name's size (px)
    bool tabUnder = false, tabFits = true;  // the names under the floors where the five fit; the five fit at all (TabNamePx)
    float more = 0;                         // what each line of a name past its first adds to its row (px, whole base px: EVERY NAME WHOLE)
    RowsPlan plan;                          // (each row's lines)
    int n = 0, allies = 0;                  // the rows it is laid out for: the contacts', the allies'
    Cap ally;                               // the allies' heading's capital
    float allyIn = 0, allyTop = 0;          // from where the next contact's row would stand to that heading, and to the first ally's row (px)
    // (HUDSPACE, design section 2 item 1: the flight gap system, h2_elements.h Gaps; the meters in a column of their own right of
    // the name, inside the capital's height; the range's column as wide as its widest figure)
    Gaps g{};
    float rangeIn = 0; // the range's column (px): the widest range Dist gives at the row's size
    float TabsTop(float) const { return g.inset + headH + (tabH > 0 ? g.iconWord : g.row); } // (the tabs: closer to both, they are its header's)
    float More(int i) const { return i < 0 || i >= kListMost ? 0 : (plan.lines[i] - 1) * more; } // (row i's further lines, px)
    float MoreTo(int n) const // (... of the rows before `n`)
    {
        float s = 0;
        for (int i = 0; i < n; ++i)
            s += More(i);
        return s;
    }
    float RowTop(int i, float u) const { return TabsTop(u) + (tabH > 0 ? tabH + g.iconWord : 0) + i * (rowH + rowGap) + MoreTo(i) + (Foot() && i >= n ? allyTop : 0); }
    // (the allies' heading stands, a row of theirs under it or none)
    bool Foot() const { return (allies > 0 || plan.head) && !plan.gives.foot; }
    // (that heading's)
    float FootTop(float u) const { return RowTop(n, u) - allyTop + allyIn; }
};
// THE FILTER TABS (the maintainer, 12 Dec 19:22: "K&M should get the row of all tabs, like vanilla FL"; decided list.tabs):
// where the mouse picks the list's filter (Model::filter has a value: the keyboard form's), a row under the header of the
// game's five filters in its order (h2_model.h ListFilter), each its button's own icon (the install's, h2_picread.h
// kFilterIcons; none read: its place kept clear) over its name in a small row of text (his 19:22 rule for every HUD 2
// button). The picked one: its icon, its name and the bar under it in the yellow of the docked windows' picked tab
// (h2_iconcell.cpp's current cell; the maintainer, 17 Dec 14:46 "Left names, yellow pick"); the others dimmer. A click on one is ActionKind::Filter, the pad's LB filter chord's own action
// (u; the list's inner sizes: an icon 24 u, its name 13 u - its type role's own smallest, h2_paint.h kRoleLeastU -,
// the picked bar 2 u, 3 u under the name)
constexpr float kTabIcon = 24, kTabName = kRoleLeastU[kRoleTabName], kTabBarDrop = 3, kTabBar = 2;
// the tabs stand: the filter read, the keyboard and mouse the device (the pad picks it with its LB filter chord)
bool TabsOn(const Model& m) { return m.filter.Has() && m.input.device.Has() && m.input.device.v == kDeviceKeys; }
// THE THREAT SCOPE IN THIS PANEL, its upper part (the maintainer, OW 2518; h2_sphere.h SphereLook::scope): the height it takes
// over the rows (px; 0: none), at the HUD size's scale as the list (h2_sphere.h ScopeK). While it stands the list stands at its
// whole cap's height and at its widest whoever is listed, so the scope never moves; in calm the list is its own width, and
// widens with the scope's room by the panels' one glide; the height is in its column's budget (CapRows, ListTallest)
// (the player's choice of it, the HUD parts' one row: Given::partsSecond, h2_sphere.h SphereWorn. It extends when a threat comes
// in range and retracts when none is, OW 2535, by the panels' one glide: with no threat the list is as ever. ScopeMost: what the
// column keeps for it, a threat in range or not, so the list's cap never moves)
float ScopeOver(const Model& m, const ElementOut& e, const FrameIn& in, Painter& p);
float ScopeMost(const Model& m, const FrameIn& in, Painter& p) { return ScopeHigh(in.sphere, m, 1080 * p.Base().s, true); }
constexpr double kScopeMoveS = 0.6; // (as long as the panels' glide takes at most to open or close the scope's room; the hold before a close: h2_grow.h kGrowHold)
// each tab's cell across the content (x0 .. x1): as wide as its icon (`need`: the room the five and the longest name ask; the names' size
// TabNamePx made them fit the content's width). The list's width holds them (ListWidth), whatever is listed, so a tab never moves when
// another is picked
struct TabCells
{
    float x[kFilters] = {}, w[kFilters] = {};
    float need = 0, gap = 0; // (gap: between two cells, px)
};
// THE TABS' NAMES (the maintainer, 18 Dec, OW 2111-2117 and 2128-2130: option E): the game's own names - ids 1571 1276 1277
// 1312 1572 (h2_buttonnames.h, the one table; inventory.tsv rows 14-18: "Important", "Ships", "Solars", "Loot", "All") in the
// HUD's capitals; ONE name shown: the tab the pointer is over, else the picked one (TabShown). It stands at the row's right end, on the
// icons' own line, so the row is one icon high and what it saves is the ships'; the icons are packed at its left, and none moves as
// another's name shows. The row holds the longest name
const wchar_t* TabWord(int i) { return kFilterWords[i]; }
// the room the five tabs ask: their icons, the gaps between them, and beside them the longest name at `px`
float TabsNeed(Painter& p, float u, float icon, float px, float* gap = nullptr)
{
    RoleAs vo(p, kRoleTabName);
    const Gaps g = PanelGaps(p, u);
    if (gap)
        *gap = g.row;
    float longest = 0;
    for (int i = 0; i < kFilters; ++i)
        longest = std::max(longest, p.Width(TabWord(i), px));
    return kFilters * icon + (kFilters - 1) * g.row + g.column + longest;
}
// THE NAMES' SIZE (the maintainer, 12 Dec 21:16, the names at 800 x 600: "All names, smaller"): every tab keeps its whole
// name, its icon its size; the names at kTabName u on the floors as every word (Painter::FloorPx), and where the five do not
// fit the content's width `room` at that (800 x 600: the 14 px text floor in a wider face, Bretonia's the widest), the largest
// whole px from it down at which they do, never under their role's own smallest (kRoleTabName: kTabName u, under the floors -
// h2_paint.h kRoleLeastU). One rule at every screen size. `under`: they stand under the floors; `fits` false: not even at
// the role's smallest (the icons then stand closer: said in the frame's report)
float TabNamePx(Painter& p, float u, float room, bool& under, bool& fits)
{
    // (the least as the role's own smallest stands in flight - LeastAs: never under the floor's 13/17 - so the search and the
    // paint agree)
    const float icon = kTabIcon * u, start = std::max(kTabName * u, p.FloorPx());
    const float least = std::ceil(std::max(kTabName * u, p.Scene().flight ? p.TypeFloorPx() * kTabName / 17.0f : 0.0f));
    const float soft = 0.05f * p.Base().s; // (the list is as wide as they ask: the same sum taken twice, off by a float's end)
    under = false, fits = true;
    if (TabsNeed(p, u, icon, start) <= room + soft)
        return start;
    under = true;
    for (float at = std::floor(start); at >= least; --at)
        if (TabsNeed(p, u, icon, at) <= room + soft)
            return at;
    fits = false;
    return least;
}
TabCells ListTabs(Painter& p, const ListRows& lay, float x0, float x1, float u)
{
    TabCells t;
    t.need = TabsNeed(p, u, lay.tabIcon, lay.tabPx, &t.gap);
    // (packed at the left end; under the room only where the outline cuts into the tabs' band, the content's width they were sized for)
    t.gap = std::max(0.0f, t.gap + std::min(0.0f, x1 - x0 - t.need) / (kFilters - 1));
    for (int i = 0; i < kFilters; ++i)
        t.x[i] = x0 + static_cast<float>(i) * (lay.tabIcon + t.gap), t.w[i] = lay.tabIcon;
    return t;
}
// the filter tabs' row asked of ListLayout: the list's width (px, ListWidth's: the measure's and the paint's the same number,
// HitHold::width), and where their names' size is kept (the list's own state, HitHold::tabs) and the frame its keys read
// (TrimKey: the scale, the type and the voices)
struct TabsAsk
{
    float width;
    Trim& kept;
    const FrameIn& in;
};
// the list's own kept sizes of its tabs' names (HitHold::tabs; the list's state is defined below), its width, its rows
Trim& TabsKept(const ElementOut& e);
float& WidthKept(const ElementOut& e);
RowsPlan& PlanKept(const ElementOut& e);
void ScopeMoved(const ElementOut& e, float scope, double t); // (the scope's room as measured: when it last changed is kept)
float ScopeTall(const ElementOut& e, float asks, float extra, float cap); // (the list's own part's height under the scope: MeasureList; `extra`: RowsPlan)
float ScopeSpare(const ElementOut& e);                       // (... what it stands taller than the cap's now, px: rows of allies stand there too, PlanRows)
// the living cue's row (HitHold::cue: one, or none), made anew by each measure
std::vector<Contact>& CueKept(const ElementOut& e);
// what the list's rows are made of this frame: the contacts, or in its bare form (ElementOut::bare) the living cue's row alone
const std::vector<Contact>& ListFrom(const Model& m, const ElementOut& e) { return e.bare ? CueKept(e) : RowsFrom(m); }
// its rows this frame, into `idx`: the contacts' (how many: returned), then the allies' (`all`: with them)
int ListRowsAt(const Model& m, const ElementOut& e, int* idx, int& all)
{
    Foot foot = PlanKept(e).foot;
    foot.rows = std::min(foot.rows, static_cast<int>(m.allies.size()));
    const int n = ListOrder(m, e, ListFrom(m, e), foot, e.rows, idx);
    AllyOrder(m, foot, idx + n);
    return all = n + foot.rows, n;
}
// row i of them
const Contact& RowOf(const Model& m, const ElementOut& e, const int* idx, int n, int i) { return (i < n ? ListFrom(m, e) : m.allies)[static_cast<size_t>(idx[i])]; }
// its header's count: how many are hostile; awake in calm, how many are in range. "": neither known
std::wstring CountWord(const Model& m)
{
    return CalmWakes(m) ? std::to_wstring(m.awake.rows.size()) + L" IN RANGE" : m.hostiles.Has() ? std::to_wstring(m.hostiles.v) + L" HOSTILE" : std::wstring();
}
// THE ROW'S MARKS BEFORE ITS NAME (u; the maintainer's breathing rule, at least 1 px between the held row's box, the arrow and
// the name on every screen and size; its box's shorter arms approved 18 Dec, OW 2111-2113; HUDSPACE build 1b): the box's bar
// 6 u (its arms at most 10 u, at least 4 u: the right arms' own least, ListWords), a gap, the hostile's arrow (Painter::Mark,
// 1.1 x 8 u), a gap, the name. The name stands as far left as they allow, never further right than its icon and gap put it;
// the arrow and the arms are placed from the name. Measured on the bench's pictures at nine screens x Small / Normal / Large:
// every gap 1 px clear or more (lane_scratch\hudspace\build\diag\notes.md, JOB 1b)
constexpr float kMarkBar = 6, kMarkArmLeast = 4, kMarkArmMost = 10, kMarkArrowAt = 17, kMarkArrowHalf = 8, kMarkArrowW = 1.1f * kMarkArrowHalf;
// the arms' end to the arrow: 2 u, 1.8 base px at least (1 px at 800x600); the arrow to the name's box: 1.2 base px (its letters'
// side bearing adds the rest)
float MarkArmGap(Painter& p, float u) { return std::max(2 * u, 1.8f * p.Base().s); }
float MarkNameGap(Painter& p) { return 1.2f * p.Base().s; }
// a row icon's soft edge, each side (a picture's filtered rim): in base px x s like every room of the row, so the list stands
// as wide on every screen (it was 1 screen px: 2 / s base px over the two sides, a list under its cap 1.6 base px wider at
// 800x600 than at 1920x1080 - the box gate, lead 18 Dec)
float IconSoft(Painter& p) { return 1.0f * p.Base().s; }
// the name's least distance from the row's left end that the marks leave
float MarksNeed(Painter& p, float u) { return (kMarkBar + kMarkArmLeast + kMarkArrowW) * u + MarkArmGap(p, u) + MarkNameGap(p); }
// `n` contact rows and `allies` of them under their heading; `tabs`: the filter tabs' row under the header, their
// names sized for the content's width (TabNamePx), kept per scale, room, floor and face - measured once, a lookup on every
// frame after (the measure's room search and the paint ask it 2 to 6 times a frame; the trials cost 0.6-3.9 us a time)
// (`plan`: the rows' lines; none: one a row)
ListRows ListLayout(Painter& p, float u, int n, int allies, bool bare = false, const TabsAsk* tabs = nullptr, const RowsPlan* plan = nullptr)
{
    ListRows r;
    r.n = n, r.allies = allies;
    if (plan)
        r.plan = *plan;
    r.title = CapOf(p, kRolePanelTitle, kListTitle * u), r.st = CapOf(p, kRoleStatus, kListTitle * u);
    r.row = CapOf(p, kRoleListRow, kListRow * u), r.held = CapOf(p, kRoleListHeld, kListRow * u);
    r.chipH = p.SignH(), r.ext = p.StatusReach();
    r.bare = bare;
    r.headH = bare ? 0 : std::max({r.chipH, r.title.H(), r.st.H() + 2 * r.ext}); // (a chip's light is no room: design section 1)
    r.g = PanelGaps(p, u), r.base = p.Base();
    // (HUDSPACE: the row is its capital; the marks stand in the row gap, the meters beside the name inside the capital:
    // whole pixels, each floor((C - 1) / 2), 1 px between - design section 3)
    r.lineH = std::max(r.row.H(), r.held.H());
    // (THE METERS UNDER THE NAME, design B, the maintainer 18 Dec 06:55, OW 2128-2130; list.meters OW 1743: shield over hull,
    // two meters under the row from the name's start to the range's end, each high enough for its ship's own equipment's picture
    // (OW 1697, 2210, 2306: kMeterU), a base px between them; the shield's under the names' descenders, kMeterAir clear of
    // them (g j p q y: a line through them read as a strike - the bench's 800 x 600, 18 Dec), so a row is the line, its
    // descenders and two meters, each in whole base px)
    const float bs = p.Base().s;
    auto whole = [&](float v) { return bs * std::max(1.0f, roundf(v * u / bs)); };
    const float desc = std::max(CapOf(p, kRoleListRow, kListRow * u, L"gjpqy").foot - r.row.foot, CapOf(p, kRoleListHeld, kListRow * u, L"gjpqy").foot - r.held.foot);
    r.barH = std::max(whole(kMeterU), kMeterLeast * bs), r.barGap = kMeterAir * bs, r.rowGap = whole(kRowGapU);
    r.barDrop = bs * (ceilf(p.Base().Of(std::max(0.0f, desc))) + kMeterAir); // (Of: x s and back free of float noise)
    // (a name's further line: its capital and the descenders over it, whole base px up)
    r.more = bs * ceilf(p.Base().Of((r.lineH + std::max(0.0f, desc)) * (r.plan.gives.px > 0 ? r.plan.gives.px / (kListRow * u) : 1.0f)));
    r.rowH = r.lineH + r.barDrop + 2 * r.barH + r.barGap;
    // (drawn on the screen's grid: a name's letters go to whole px, so what is left of a row under its tails and over the next
    // name holds two meters of whole px, a px clear of both and between - each as high as it stands here where that fits, less
    // where a base px is under a screen's; every row's the same. The letters measured as this screen draws them, either voice)
    r.drawnTop = std::min(r.row.top, r.held.top), r.drawnFoot = std::max(r.row.foot, r.held.foot) + std::max(0.0f, desc);
    bool read = false;
    for (const int role : {kRoleListRow, kRoleListHeld})
    {
        RoleAs vo(p, role);
        float top = 0, foot = 0, none = 0;
        if (!p.InkRows(L"H", kListRow * u, top, none, true) || !p.InkRows(L"gjpqy", kListRow * u, none, foot, true))
            continue;
        r.drawnTop = read ? std::min(r.drawnTop, top) : top, r.drawnFoot = read ? std::max(r.drawnFoot, foot) : foot, read = true;
    }
    const float letters = ceilf(r.drawnFoot) - floorf(r.drawnTop);
    r.drawnGap = std::max(1.0f, roundf(r.barGap));
    r.drawnH = std::max(2.0f, std::min(roundf(r.barH), floorf((floorf(r.rowH + r.rowGap + 0.01f) - letters - 2 - r.drawnGap) / 2)));
    // (the icon as tall as the capital; the names right of the held row's box: its bar, a gap, the WHOLE icon, a gap - every
    // row's icon its own size, the held one's too: the maintainer 18 Dec, "Whole Icon", OW 2116)
    r.icon = std::min(r.g.C, r.lineH);
    r.nameX = std::max(std::min(r.icon + r.g.iconWord, MarksNeed(p, u)), kMarkBar * u + 2 * MarkArmGap(p, u) + 2 * IconSoft(p) + r.icon);
    {
        RoleAs vo(p, kRoleListRow);
        // (kept: every layout asks it, four a frame, 49 letters each until 21 Dec 2026)
        constexpr int kRangeWord = 1;
        r.rangeIn = p.WidthKept(kRangeWord, kListRow * u, [](Painter& at, float px) { return at.Width(DistWidest(at, px), px); });
    }
    if (tabs && !bare && !r.plan.gives.tabs) // (the icons, the shown one's name beside them)
    {
        // (the content's width: the list's less its two insets - the one derivation, the measure's and the paint's)
        const float room = tabs->width - 2 * r.g.inset;
        const uint64_t key = TrimKey(Hash().F(room).F(p.FloorPx()), p, u, tabs->in);
        float none = 0;
        int said = 0; // (bit 0: under the floors, bit 1: the five fit)
        if (tabs->kept.Find(key, r.tabPx, none, &said))
            r.tabUnder = (said & 1) != 0, r.tabFits = (said & 2) != 0;
        else
        {
            r.tabPx = TabNamePx(p, u, room, r.tabUnder, r.tabFits); // (first: Put reads the flags it sets)
            tabs->kept.Put(key, r.tabPx, 0, (r.tabUnder ? 1 : 0) | (r.tabFits ? 2 : 0));
        }
        r.tabIcon = kTabIcon * u;
        r.tab = CapOf(p, kRoleTabName, r.tabPx); // (on every frame: its face made while it is not shown)
        r.tabH = r.tabIcon;
    }
    // (the allies' heading: a caption's gap and a mark's either side of the line over it, a row's under it; with no contact over them, none before it)
    r.ally = CapOf(p, kRoleStatus, kAllyTitle * u);
    r.allyIn = n > 0 ? r.g.iconWord + r.g.caption - r.rowGap : 0, r.allyTop = r.allyIn + std::max(r.ally.H(), CapOf(p, kRolePanelTitle, kAllyTitle * u).H()) + r.g.row;
    // (the header, a row gap, the tabs and a row gap, the rows a row gap apart; no gap after the last row, nor after the allies' heading with
    // no row under it: the inset)
    const int rows = n + allies;
    r.H = 2 * r.g.inset + r.headH + (r.tabH > 0 ? r.tabH + 2 * r.g.iconWord - r.g.row : 0) + rows * (r.rowH + r.rowGap) + r.MoreTo(rows) + (r.Foot() ? r.allyTop : 0);
    if (rows > 0 || r.Foot())
        r.H += allies > 0 || !r.plan.head ? r.g.row - r.rowGap : 0.0f;
    return r;
}
float ListMost(const Model& m, const Row& row, const ElementOut& e, const FrameIn& in, Painter& p, float u); // the most it may be: its row's (RowMost) and what the arch leaves
float ListWidth(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u);
float CueWidth(const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, const ListRows& lay);
float CueRoom(Painter& p, const Row& row, const ListRows& lay, float wide, float u);
// THE LIST'S ROWS are its own at every HUD size (the maintainer, 18 Dec 06:15, OW 2114-2117: "Small is small, Normal is
// Normal, Large is Large"; hudspace\sizes\study.md R3): the height follows the text as everything hung on it does
// ITS HARD CAP IN SHIPS, a one-line row each (the allies take the rows left, or one past it with their heading: PlanRows): Row::maxRows (the game's own 8) where the worst that
// can stand over the list leaves them (h2_edges.h ListRoom), else as many as fit there - one rule at every size, the same for a
// size on every screen. THE ONE COUNT: the mouse's filter tabs are no row of it, so a size shows as many ships with them as
// without; their height is the list's own over them (ListTallest), which the Neural Net panel leaves it (h2_edges.cpp NnMost). NEVER UNDER
// kRowsLeast at any size (the maintainer, OW 2785: "under no circumstance are we to have only just two targets even when the HUD is
// Large"): the column keeps that room whatever else asks for it (ListTallest), the screen's ceilings count it (space.h)
constexpr int kRowsLeast = 3;
// ... and their names whole on any lines they ask (Gives): kMoreLeast lines past their first have room of their own, two lines each, as a
// pilot's first and last name ask at Large (the screen's ceilings count them: space.h)
constexpr int kMoreLeast = 3;
constexpr float kSmaller = 7 / 9.0f; // a name's letters one step smaller: Normal's to Large's (h2_elements.cpp kNormalEmB, kLargeEmB)
// (... in px, never under the floor; its own where that is no smaller)
float LesserPx(const Painter& p, float u) { return std::max(std::min(kListRow * u, p.FloorPx()), kSmaller * kListRow * u); }
int CapRows(const Model& m, const Row& row, const FrameIn& in, Painter& p, float u)
{
    const ListRows one = ListLayout(p, u, 1, 0);
    const float step = one.rowH + one.rowGap, head = one.H - step + p.Reach(1) + p.Reach(3);
    const float holds = floorf((ListRoom(in, p, u, 1080 * p.Base().s) - head - ScopeMost(m, in, p)) / step + 0.02f);
    return std::max(kRowsLeast, std::min(row.maxRows, holds < 1000 ? static_cast<int>(holds) : 1000));
}
int LinesOf(Painter& p, ElementOut& e, const std::wstring& name, float px, float room, float rest);
float RestRoom(const ListRows& one, float room, float u);
float NameRoom(Painter& p, const Row& row, const ListRows& one, float wide, float u);
// THE ALLIES' FOOT, PAST THE CAP: where the contacts take all the rows of the cap, its least (its heading and one row) stands under them all
// the same, the list with it no taller than kFootRows one-line rows - what the HUD's fixed share of the screen leaves it (space.h: the
// fullest pad scene with LB held is at its ceiling with 6 ships and 2 allies about; an eighth row passes it) - or than its cap where that
// is more. So up to five ships keep their rows whoever fights beside us, at every cap. Its rows' height then (px), and what of it is over
// the cap's (`one`: a layout with a contact's row)
constexpr int kFootRows = 7;
// WITH THE THREAT SCOPE WORN the panel has no such room, the scope has it: the foot's rows stand in the cap, and where two ships and one ally
// pass it the ships have the whole cap, the heading under it says how many fight, and an ally has a row where the ships leave one ("the
// enemies first"; the held target still has his: PlanRows)
float FootCap(const ListRows& one, int most, bool scope) { return (scope ? most : std::max(most, kFootRows)) * (one.rowH + one.rowGap); }
float FootOver(const ListRows& one, int most, bool scope)
{
    const float step = one.rowH + one.rowGap;
    return scope ? one.allyTop : std::min(one.allyTop + step, FootCap(one, most, false) - most * step);
}
// a name's lines in letters `at` px high, where it asks more than one in its own, `px` (else its one)
int LinesAsked(Painter& p, const std::wstring& name, float px, float at, float room, float rest)
{
    const int own = static_cast<int>(NameLines(p, name, px, room, rest).size());
    return at < px && own > 1 ? std::max(1, static_cast<int>(NameLines(p, name, at, room, rest).size())) : std::max(1, own);
}
// WHAT GIVES WAY TO VERY LONG NAMES, so that the three rows stand and no name is cut: past kMoreLeast lines more than one each, or past the
// rows its cap (`most`) has over three where that is more, by the
// three longest names of all listed - whoever attacks or is targeted changes nothing -, first the allies' foot, then the filter tabs'
// line, then the letters of the names on more lines than one, a step smaller, never under the floor; what is still over extends the panel.
// AN ALLY HELD AS THE TARGET has his row besides (`his`): where that and the names pass the same room the heading over him gives way first, then
// the letters - never the tabs, which a click on an ally does not take from the pointer
Gives GivesOf(Painter& p, const Model& m, int most, const ListRows& one, float room, float u, bool his = false)
{
    Gives g;
    const float px = kListRow * u, rest = RestRoom(one, room, u), less = LesserPx(p, u);
    const auto ask = [&](float at) {
        int more[kRowsLeast] = {}; // (the longest first)
        for (const Contact& c : RowsFrom(m))
            if (Above(m, c) && c.name.Has())
                for (int its = LinesAsked(p, c.name.v, px, at, room, rest) - 1, i = 0; i < kRowsLeast; ++i)
                    if (its > more[i])
                        std::swap(its, more[i]);
        return static_cast<float>(more[0] + more[1] + more[2]);
    };
    const float lines = ask(px), own = std::max(kMoreLeast * one.more, static_cast<float>(most - kRowsLeast) * (one.rowH + one.rowGap)) + 0.5f * p.Base().s;
    g.over = lines * one.more;
    const auto smaller = [&] {
        if (less < px)
            g.px = less, g.over = ask(less) * p.Base().s * ceilf(p.Base().Of(one.more * less / px));
    };
    if (g.over <= own)
    {
        const float all = g.over + one.rowH + one.rowGap;
        if (his && all > own)
            g.foot = true;
        if (his && all > own + one.allyTop)
            smaller();
        return g;
    }
    g.foot = true;
    const float line = kTabIcon * u + 2 * one.g.iconWord - one.g.row; // (the tabs': ListLayout)
    if (g.over > own + one.allyTop)
        g.tabs = TabsOn(m);
    if (g.over > own + one.allyTop + (g.tabs ? line : 0.0f))
        smaller();
    return g;
}
// its rows this frame, in THE HARD CAP (the maintainer, 19 Dec, OW 2271: "the target list (which must have a hard cap)"): the contacts'
// never taller than `most` one-line rows (CapRows), each row with its name's lines (`room` px a line), the target's first, then whoever
// attacks (RowRank), then the newest; the allies' foot in the room they leave - the panel's as it stands, ScopeSpare -, its least past it
// where they leave none (FootCap; h2_allies.h AllyRows): the column keeps that room, an ally about or not (ListTallest)
RowsPlan PlanRows(Painter& p, const Model& m, int most, bool scope, ElementOut& e, const ListRows& one, float room, float u)
{
    RowsPlan r;
    r.most = most;
    const std::vector<Contact>& from = RowsFrom(m);
    const bool his = std::any_of(m.allies.begin(), m.allies.end(), [&](const Contact& a) { return Same(a.id, m.target.id); }); // (the held target an ally)
    Hash names; // (found once for the names listed, their room and type: the measure asks every frame)
    names.I(TabsOn(m)).I(his).I(most).F(room).F(u).F(p.FloorPx()).I(p.VoiceOf());
    for (const Contact& c : from)
        if (Above(m, c))
            names.Fact(c.name);
    const RowsPlan& was = PlanKept(e);
    r.givesKey = names.h | 1, r.gives = was.givesKey == r.givesKey ? was.gives : GivesOf(p, m, most, one, room, u, his);
    const Gives g = r.gives;
    const float name = g.px > 0 ? g.px : kListRow * u, more = g.px > 0 ? p.Base().s * ceilf(p.Base().Of(one.more * g.px / (kListRow * u))) : one.more, rest = RestRoom(one, room, u);
    const auto listed = [&] { return static_cast<int>(std::count_if(from.begin(), from.end(), [&](const Contact& c) { return AboveFoot(m, c, r.foot); })); };
    r.foot.none = true;
    const int all = listed();
    const float step = one.rowH + one.rowGap;
    auto high = [&](int n, int allies) { // (their rows' height over r.foot, each row's lines kept)
        int idx[kListMost];
        const int rows = ListOrder(m, e, from, r.foot, n, idx);
        float h = (rows + allies) * step + (allies > 0 && !g.foot ? one.allyTop : 0);
        for (int i = 0; i < rows + allies; ++i)
        {
            const Contact* c = i < rows ? &from[static_cast<size_t>(idx[i])] : nullptr; // (an ally's row is one line: AllyWords)
            r.lines[i] = c && c->name.Has() ? LinesOf(p, e, c->name.v, kListRow * u, room, rest) : 1;
            r.lesser[i] = g.px > 0 && r.lines[i] > 1;
            if (r.lesser[i])
                r.lines[i] = LinesOf(p, e, c->name.v, name, room, rest);
            h += (r.lines[i] - 1) * more;
        }
        return h;
    };
    const int room4 = std::min(most, kListMost - kAllyRowsMost); // (rows over the foot at most)
    const auto fits = [&](int n, int allies) {
        return high(n, allies) <= (allies == 1 ? FootCap(one, most, scope) : most * step + (allies > 1 ? ScopeSpare(e) : 0.0f)) + 0.5f * p.Base().s;
    };
    // THE FOOT FIRST, by the contacts that are no allies: how many rows it has never depends on who stands over it for want of one
    r.n = std::min(all, room4), r.allies = static_cast<int>(m.allies.size());
    // (three rows always stand, the target's and an attacker's among them, whatever lines their names ask, in a fight and awake in calm)
    const int least3 = std::min(all, kRowsLeast);
    AllyRows(r.n, r.allies, least3, fits);
    if (scope && r.allies > 0 && !fits(r.n, r.allies))
    {
        const int asked = std::min(static_cast<int>(m.allies.size()), kAllyRowsMost);
        const auto left = [&](int n, int allies) { return high(n, allies) - one.allyTop <= most * step + 0.5f * p.Base().s; }; // (the heading under the cap: FootOver)
        r.head = true, r.allies = 0;
        for (r.n = std::min(all, room4); r.n > least3 && !fits(r.n, 0);)
            --r.n;
        while (r.allies < asked && left(r.n, r.allies + 1))
            ++r.allies;
    }
    // (the names have the foot's room: Gives. The held target's row stands in any case, an ally's under the ships' and never in the place of one)
    if (g.foot)
        r.allies = 0, r.head = false;
    if (his && r.allies == 0)
        r.allies = 1;
    const float settled = high(r.n, r.allies);
    // THEN THE ROWS OVER IT, the allies it has none for among them where the picked filter lists them, each in his place there (ListOrder:
    // after every enemy): as many as fit, never fewer rows than without them - where long names would make them fewer, none of them
    r.foot.rows = r.allies;
    const int least = r.n;
    const auto over = [&] {
        r.foot.none = false, r.n = std::min(listed(), room4);
        while (r.n >= least && !(fits(r.n, 0) && fits(r.n, r.allies)))
            --r.n;
        if (r.n < least)
            r.foot.none = true, r.n = least;
    };
    if (r.allies > 0)
        over();
    // (the held target always has a row, OW 896: an ally with none, there or over it, takes the foot's last)
    int idx[kListMost];
    const int rows = ListOrder(m, e, from, r.foot, r.n, idx);
    if (std::any_of(m.allies.begin() + r.allies, m.allies.end(), [&](const Contact& a) { return Same(a.id, m.target.id); }) &&
        std::none_of(idx, idx + rows, [&](int i) { return Same(from[static_cast<size_t>(i)].id, m.target.id); }))
        r.foot.lifts = true, over();
    r.extra = std::max(0.0f, high(r.n, r.allies) - settled);
    return r;
}
} // namespace

float ListTallest(const Model& m, const FrameIn& in, Painter& p, float u)
{
    if (in.layout)
        for (const Row& row : in.layout->rows)
            if (row.kind == kElList)
            {
                // (the tabs at the width the list's cap gives them: where their names take two lines, they take them there)
                Trim names;
                const TabsAsk ask{RowMost(row, p, u), names, in};
                const TabsAsk* const tabs = TabsOn(m) ? &ask : nullptr;
                const int rows = CapRows(m, row, in, p, u);
                const ListRows one = ListLayout(p, u, 1, 0);
                // (the rows that always stand, kRowsLeast, with the longest names of all listed - so whoever attacks or is targeted
                // changes nothing - and the allies' foot's least under them, an ally about or not: what they ask over the cap, less what
                // gave way to them: Gives)
                int n = 0;
                for (const Contact& c : m.contacts)
                    n += Above(m, c);
                const Gives g = GivesOf(p, m, rows, one, NameRoom(p, row, one, ask.width, u), u);
                const bool scope = ScopeMost(m, in, p) > 0; // (an ally's row: with the scope the held one's)
                const float step = one.rowH + one.rowGap, line = g.tabs ? kTabIcon * u + 2 * one.g.iconWord - one.g.row : 0.0f;
                const float asks = std::min(n, kRowsLeast) * step + g.over + (g.foot ? 0.0f : one.allyTop) + step - line;
                return ListLayout(p, u, rows, 0, false, tabs).H + std::max(FootOver(one, rows, scope), asks - rows * step) + p.Reach(1) + p.Reach(3) + ScopeMost(m, in, p);
            }
    return 0;
}
uint64_t ListNamesKey(const Model& m)
{
    // (a sum: their order changes nothing; the threat scope over the rows, the player's choice, is in ListTallest too)
    uint64_t all = !SecondForm(m, "sphere") && !TurnedOff(m, "sphere") ? 0x5C09E : 0;
    for (const Contact& c : m.contacts)
        if (Above(m, c))
            all += Hash().Fact(c.name).h;
    return all;
}

Size MeasureList(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, float, float, float, int)
{
    Size s;
    // (the filter tabs: where the mouse picks the filter; a filter picked, its header and tabs stand with no row under them, so
    // the next one is still a click away. In calm the list hides whole, a filter picked or not - the maintainer's 12 Dec 21:16
    // "Hide it all" and "Hide in calm", decided list.tabs.calm - by the calm layer, which shows it while the pointer is over
    // where it stands: h2_sense.h CalmHides, h2_frame.cpp Place)
    const bool tabs = TabsOn(m), picked = tabs && m.filter.v >= 0 && m.filter.v < kFilterNone;
    const float wFrom = row.w * u; // (the width its row gives it, its most: Size::wFrom)
    const float wide = ListWidth(m, row, e, in, p, u); // (first, with the layout: its type made while it is not shown, h2_kinds.h KindFns::measure)
    const TabsAsk ask{wide, TabsKept(e), in};
    // (Size::rows and ElementOut::rows count the contacts alone)
    const ListRows one1 = ListLayout(p, u, 1, 0);
    const int most = CapRows(m, row, in, p, u);
    const RowsPlan plan = PlanKept(e) = PlanRows(p, m, most, ScopeMost(m, in, p) > 0, e, one1, NameRoom(p, row, one1, wide, u), u);
    // (its height at its cap, which it stands at while the scope is over it, whoever is listed: ScopeTall. The rows that always stand (kRowsLeast)
    // keep every line of their names, OW 2226: where very long ones ask more, the panel extends by that and stays so, as for the allies' foot)
    const float capH = ScopeMost(m, in, p) > 0 ? ListLayout(p, u, most, 0, false, tabs ? &ask : nullptr).H : 0.0f;
    const ListRows lay = ListLayout(p, u, plan.n, plan.allies, false, tabs ? &ask : nullptr, &plan);
    const float scope = ScopeOver(m, e, in, p); // (the threat scope's room over the list, while a threat is in range)
    // (AN EMPTY LIST IN CALM TOO: where the pointer can bring the list back it comes with its header and its filters though nothing is
    // listed - else, with no filter picked and no threat about, nothing stood there to hover and the filters were out of reach (the
    // maintainer, 21 Dec 2026: "I wasn't initially able to bring the target list up when I hovered my mouse over it"))
    const bool none = plan.n + plan.allies <= 0 && !((picked || CalmReveals(m)) && lay.tabH > 0);
    // (measured whole, so its whole place is known while calm hides it; a living cue's row alone where the calm layer asks for
    // it - h2_frame.cpp Place - and where no whole list can be brought back: the pad, no row to bring, no fact of it known)
    std::vector<Contact>& cue = CueKept(e);
    cue.resize(1);
    if (!CueRow(m, cue[0]))
        cue.clear();
    e.bare = !cue.empty() && (e.bare || none || e.noneKnown || !(CalmReveals(m) || CalmWakes(m)));
    if (e.bare)
    {
        // (its name whole too: past the box's cap on more lines)
        const ListRows one = ListLayout(p, u, 1, 0, true);
        const float width = CueWidth(row, e, in, p, u, one);
        RowsPlan& its = PlanKept(e) = RowsPlan();
        its.n = 1;
        if (!cue.empty() && cue[0].name.Has())
            its.lines[0] = LinesOf(p, e, cue[0].name.v, kListRow * u, CueRoom(p, row, one, width, u), RestRoom(one, CueRoom(p, row, one, width, u), u));
        s.w = width + p.Reach(0) + p.Reach(2), s.h = ListLayout(p, u, 1, 0, true, nullptr, &its).H + p.Reach(1) + p.Reach(3), s.rows = 1, s.wFrom = wFrom;
        return s;
    }
    if (none)
    {
        s.none = "no contacts";
        return s;
    }
    WidthKept(e) = wide;
    // (the scope's room over the list as it is: the list's own part never changes for it. When it opens or closes: ScopeMoved.
    // WHILE THE SCOPE STANDS IT KEEPS ONE PLACE, OW 1984, 2000: it stands over the list's cap's height, whoever is listed -
    // the list's own part at its foot as ever, the rows it does not have left empty between them; a ship that joins or leaves
    // changes the list alone. The allies' foot under a list with no row to spare extends the panel by its least, once: the panel keeps
    // that height while the scope stands, whoever leaves, so the scope never goes back and forth with the fight)
    ScopeMoved(e, scope, m.given.t);
    const float high = scope > 0 ? ScopeTall(e, lay.H, plan.extra, capH) + scope : lay.H;
    s.w = wide + p.Reach(0) + p.Reach(2), s.h = high + p.Reach(1) + p.Reach(3), s.rows = plan.n, s.wFrom = wFrom;
    for (int i = 0; i < 4; ++i) // (the scope stands in its outline: h2_sphere.cpp SolvePlace)
        s.reach[i] = p.Reach(i);
    return s;
}

// Its full form (KindFns::most), one: its header and tabs at its width over its most contacts (the allies stand in the same height)
Size MostList(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, int form, int)
{
    Size s;
    if (form > 0)
        return s;
    const float wide = ListWidth(m, row, e, in, p, u);
    const TabsAsk ask{wide, TabsKept(e), in};
    const TabsAsk* const tabs = TabsOn(m) ? &ask : nullptr;
    s.wFrom = row.w * u, s.rows = std::max(1, std::min(CapRows(m, row, in, p, u), kListMost));
    const float scope = ScopeMost(m, in, p); // (the scope's room when it stands: the list at its widest then, ListWidth)
    s.w = (scope > 0 ? std::max(wide, ListMost(m, row, e, in, p, u)) : wide) + p.Reach(0) + p.Reach(2);
    s.h = ListLayout(p, u, s.rows, 0, false, tabs).H + p.Reach(1) + p.Reach(3) + scope;
    return s;
}

// "hitting us" held by the renderer (the model carries this frame's hits): kHitHold s after a contact's last hit, kept
// per contact id in the element (the sphere's own: h2_sphere.h hitHold). "Firing at us" carries the game's threat rules' own hold
// (threat_rules.h:203 kFiringHoldSec, in the fact: h2_gamefill.h), so it is not held again here.
namespace
{
constexpr double kHitHold = 1.5;
struct HitHold
{
    static constexpr int kMax = 32;
    uint32_t id[kMax] = {};
    double last[kMax] = {};
    int n = 0;
    double t = -1;
    float rangeX[16] = {}; // each row's range column's right end, kept from the chrome (LiveEnds' reason)
    float meterX[16] = {}; // ... and its meters' right end (RowEnds: each in its own band)
    float iconX[16] = {};  // ... and its icon's middle (RowIcon)
    float iconS[16] = {};  // ... and its icon's size (px; the held row's within its box: ListWords)
    Trim trim, trimBare;   // (the list's width, and its bare row's, each kept while a cue lives: ListWidth, CueWidth)
    Trim tabs;             // (its filter tabs' names' size, its flags in `n`: ListLayout, TabNamePx)
    float width = 0;       // the width it stands at, its reach not counted (px: TabsAsk)
    float scopeWas = 0;    // the threat scope's room over the list as last measured (px), and when it last changed (MeasureList)
    double scopeAt = -1e300;
    float scopeTall = 0, scopeCap = 0; // the list's own part's height under it, the tallest since it came, and the cap's (px: ScopeTall)
    float scopeFoot = 0; // ... the tallest without the allies over the foot: the foot's room (ScopeSpare), which they never change
    float scopeOpen = 0;       // its room while it stood (px), held while the globe fades out after the last threat left (ScopeOver)
    double scopeLeft = 1e300;  // ... from then
    float titleEnd = 0;        // the header's title's end as last painted (px; 0: none): ListWords
    float asked = 0;       // (what its content asked, the cap not counted: said in the report, PaintList)
    float tabX0[kFilters] = {}, tabX1[kFilters] = {}, tabY0 = 0, tabY1 = 0; // its tabs' boxes as last painted (TabHovered)
    RowsPlan plan;         // its rows this frame (PlanRows)
    struct Lines
    {
        uint64_t key = 0;
        int n = 1;
    } lines[kMax]; // (names' lines as counted: LinesOf)
    int linesAt = 0;
    // A NAME'S LETTERS ON THEIR WAY between its own size and the smaller one (RowsPlan::lesser), by the ship: how far, 0 .. 1 (StepLetters)
    struct Letters
    {
        uint32_t id = 0;
        bool lesser = false;
        float at = 0, speed = 0;
    } letters[kListMost];
    double lettersT = -1e300;
    std::vector<Contact> cue; // (the living cue's row: CueKept)
    float nameEnd[16] = {};   // each row's name's ink's right end, as its words were last made (ListWords; a shot dims behind it)
    // what each ship on the list did that its row flashes for (StepCalls): its last hit on us and how strong, its newest rounds
    struct Call
    {
        static constexpr int kShots = 3; // (as many fly along a row at once)
        uint32_t id = 0;
        double seen = -1e300, hitAt = -1e300;
        float loss = 0, k = 0;
        bool hitting = false;
        double shot[kShots] = {-1e300, -1e300, -1e300}; // when its newest rounds were first aimed at us (Contact::shotAge)
        int shots = 0;                                  // ... how many were, the next one's place
    } calls[kMax];
    double callsT = -1e300;
    const Call* CallOf(uint32_t who) const
    {
        for (const Call& c : calls)
            if (who && c.id == who)
                return &c;
        return nullptr;
    }
    bool Held(uint32_t who, double now) const
    {
        for (int i = 0; i < n; ++i)
            if (id[i] == who)
                return now - last[i] < kHitHold;
        return false;
    }
};
HitHold& Holds(const ElementOut& e)
{
    // (the list's own state: kindState is the element's, shared with nothing; made at its first frame)
    auto& st = const_cast<ElementOut&>(e).kindState;
    if (!st)
        st = std::make_shared<HitHold>();
    return *static_cast<HitHold*>(st.get());
}
float ScopeOver(const Model& m, const ElementOut& e, const FrameIn& in, Painter& p)
{
    const float now = ScopeHigh(in.sphere, m, 1080 * p.Base().s);
    HitHold& h = Holds(e);
    const double t = m.given.t;
    if (now > 0)
        return h.scopeOpen = now, h.scopeLeft = 1e300, now;
    if (!(h.scopeOpen > 0))
        return 0;
    if (h.scopeLeft > 1e299)
        h.scopeLeft = t;
    // (THE GLOBE FADES OUT IN ITS ROOM, then the room retracts - as it extends: the room, then the globe fading in (OW 2530). The
    // sphere's light falls over kFadeOut s, h2_frame.cpp Fade; at once with the motion reduced or off)
    if (e.life && e.life->moves && t >= h.scopeLeft && t - h.scopeLeft < kFadeOut)
        return h.scopeOpen;
    return h.scopeOpen = 0, 0.0f;
}
// the tab under the pointer (FreePointer: the keyboard and mouse, the mouse not steering), read against the tabs' boxes as
// last painted (PaintList: the boxes a click picks by); -1: none, or the pointer unread (fails closed: the picked one's name).
// The tab whose name shows: that one, else the picked one (THE TABS' NAMES)
int TabHovered(const Model& m, const HitHold& h)
{
    float x = 0, y = 0;
    if (!(h.tabY1 > h.tabY0) || !FreePointer(m, x, y))
        return -1;
    if (y < h.tabY0 || y >= h.tabY1)
        return -1;
    for (int k = 0; k < kFilters; ++k)
        if (x >= h.tabX0[k] && x < h.tabX1[k])
            return k;
    return -1;
}
// (the picked one; awake in calm its rows are no filter's, so none)
int TabLit(const Model& m) { return CalmWakes(m) ? -1 : m.filter.v; }
int TabShown(const Model& m, const HitHold& h)
{
    const int k = TabHovered(m, h);
    return k >= 0 ? k : TabLit(m);
}
Trim& TabsKept(const ElementOut& e)
{
    return Holds(e).tabs;
}
std::vector<Contact>& CueKept(const ElementOut& e) { return Holds(e).cue; }
float& WidthKept(const ElementOut& e) { return Holds(e).width; }
RowsPlan& PlanKept(const ElementOut& e) { return Holds(e).plan; }
void ScopeMoved(const ElementOut& e, float scope, double t)
{
    if (HitHold& hold = Holds(e); scope != hold.scopeWas)
        hold.scopeWas = scope, hold.scopeAt = t, hold.scopeTall = hold.scopeFoot = 0;
}
float ScopeTall(const ElementOut& e, float asks, float extra, float cap)
{
    HitHold& h = Holds(e);
    if (h.scopeCap != cap) // (another size, another face)
        h.scopeCap = cap, h.scopeTall = h.scopeFoot = 0;
    h.scopeFoot = std::max(h.scopeFoot, asks - extra);
    return h.scopeTall = std::max({h.scopeTall, asks, cap});
}
float ScopeSpare(const ElementOut& e) { return std::max(0.0f, Holds(e).scopeFoot - Holds(e).scopeCap); }
// the room right of the range's column for the held row's bracket (its arms at least 4 u long over the row's top and foot, its
// upright at the content's end: ListWords): the arms' least and a caption clear of them (a mark to its word), at least icon-word
float RangeEnd(const ListRows& lay, float u)
{
    return std::max(lay.g.iconWord, lay.base.Ceil(4 * u) + lay.g.caption);
}
// the range's column (DistWidest at the row's size) and what stands from a name's end to the content's right end: icon-word,
// that column, RangeEnd (PlaceOf stands them so)
float RangeCol(const ListRows& lay, float) { return lay.rangeIn; }
float NameEndIn(const ListRows& lay, float u) { return lay.g.iconWord + RangeCol(lay, u) + RangeEnd(lay, u); }
// a row's width round a name `said`: the icon's column (ListRows::nameX), the name in its row's voice or the held one's, the
// wider, and NameEndIn
float RowWide(Painter& p, const ListRows& lay, const std::wstring& said, float u)
{
    // (design B: the name, icon-word, the range's column and the room for the held row's bracket)
    return lay.nameX + NameEndIn(lay, u) + std::max(WidthAs(p, kRoleListHeld, said, kListRow * u), WidthAs(p, kRoleListRow, said, kListRow * u));
}
} // namespace
// a name in the lines it asks of `room` (px; EVERY NAME WHOLE, h2_kinds.h WordLines): measured in the wider of the row's voice
// and the held row's, so a name never breaks anew as its row is picked
std::vector<std::wstring> NameLines(Painter& p, const std::wstring& name, float px, float room, float rest, int most)
{
    return WordLines(p, {kRoleListHeld, kRoleListRow}, name, px, room, rest, most);
}
namespace
{
// a name's room on a row `wide` px of list across (px): what RowWide charges it, the other way round
float NameRoom(Painter& p, const Row& row, const ListRows& one, float wide, float u)
{
    const float in0 = PanelGaps(p, u).inset, full = row.w * u, ya = one.RowTop(0, u);
    return wide - 2 * in0 - one.nameX - NameEndIn(one, u) - CornerIn(p, p.Outline(0, 0, full, one.H), full, ya, ya + one.lineH + one.barDrop, in0) + 0.01f * p.Base().s;
}
// ... and its further lines': no range stands beside them, so they go on to its column's right end
float RestRoom(const ListRows& one, float room, float u) { return room + one.g.iconWord + RangeCol(one, u); }
// how many lines a name asks, counted once for its words, room and type (the measure asks every frame)
int LinesOf(Painter& p, ElementOut& e, const std::wstring& name, float px, float room, float rest)
{
    HitHold& h = Holds(e);
    const uint64_t key = Hash().S(name).F(room).F(px).F(p.FloorPx()).I(p.VoiceOf()).h | 1;
    for (const HitHold::Lines& l : h.lines)
        if (l.key == key)
            return l.n;
    HitHold::Lines& l = h.lines[h.linesAt++ % HitHold::kMax];
    l.key = key, l.n = std::max(1, static_cast<int>(NameLines(p, name, px, room, rest).size()));
    return l.n;
}
// THE LIST'S WIDTH, the same in calm and in a fight, whoever is listed: what its steady content needs - its header (the targets
// key's chip, 10 u, TARGETS, the inset, the hostile count's tablet with its lines' reach either side, two digits of it), the
// filter tabs where the mouse picks the filter, and a row round the longest name of a contact listed (THE NAMES' ROOM: every one
// listed, whoever has a row this frame, so who attacks never changes it), at least kListLeastName's - and no more: no empty room
// (the maintainer, 17 Dec 20:21) -, at most its row's cap and width (RowMost), past which a name goes on under itself. It asks this at once; a width no longer asked is kept a
// while by every panel's one hold (h2_grow.h GrowHolds: OW 2139, one hold), so names that come and go do not make it breathe.
// Its panel stands in its corner
float ListMost(const Model& m, const Row& row, const ElementOut& e, const FrameIn& in, Painter& p, float u) { return std::min(RowMost(row, p, u), BesideArch(p, in, m, row, e)); }
float ListWidth(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u)
{
    HitHold& hold = Holds(e);
    Hash h;
    // (while the threat scope stands in this panel's upper part, ScopeOver: the list stands at its widest, whoever is listed, so
    // the scope never moves; in calm its own width, the change gliding with the scope's room by the panels' one motion, Frame::Grow)
    const bool scope = ScopeOver(m, e, in, p) > 0;
    h.Fact(m.input.targets.glyph).Fact(m.input.targets.key).Fact(m.input.family).F(row.w).F(row.cap).F(p.FloorPx()).I(TabsOn(m)).I(scope);
    // (the names of every contact listed, whoever has a row this frame: who attacks changes the rows, never the width)
    const bool reach = CalmWakes(m);
    h.I(reach).I(static_cast<int64_t>(m.allies.size())).F(e.rim.r).F(e.rim.cx).F(e.rim.cy).I(m.given.W).I(m.given.H);
    const auto named = [&](auto&& name) { // (... and the allies', under them)
        for (const std::vector<Contact>* of : {&RowsFrom(m), &m.allies})
            for (const Contact& r : *of)
                if (Listed(r) && r.name.Has())
                    name(r.name, of == &m.allies);
    };
    named([&](const Fact<std::wstring>& s, bool ally) { h.Fact(s).I(ally); });
    Trim& tr = Holds(e).trim;
    const uint64_t key = TrimKey(h, p, u, in);
    float kw = 0, kh = 0;
    if (tr.Find(key, kw, kh))
        return hold.asked = kh, kw;
    const ListRows lay = ListLayout(p, u, 1, 0); // (a row under the header: the foot's cut corners as near as they come)
    const float in0 = PanelGaps(p, u).inset, full = row.w * u;
    const std::vector<P> outline = p.Outline(0, 0, full, lay.H);
    const float chip = ChipW(p, in, m, m.input.targets);
    float w = (chip > 0 ? chip + 10 * u : 0) + WidthAs(p, kRolePanelTitle, L"TARGETS", kListTitle * u) + in0 +
              WidthAs(p, kRoleStatus, reach ? L"88 IN RANGE" : L"88 HOSTILE", kListTitle * u) + 2 * Painter::kStatusOver * u + CornerIn(p, outline, full, in0, in0 + lay.headH, in0);
    if (TabsOn(m))
        w = std::max(w, TabsNeed(p, u, kTabIcon * u, std::max(kTabName * u, p.FloorPx())));
    // (a corner charged to the names only where it reaches their line - the meters under it keep clear of it in their own band:
    // RowEnds -, so no row's name pays for the foot's corner)
    const float ya = lay.RowTop(0, u);
    const float corner = CornerIn(p, outline, full, ya, ya + lay.lineH + lay.barDrop, in0);
    w = std::max(w, RowWide(p, lay, kListLeastName, u) + corner);
    // (an ally's row shows no range: his name has that column's room too, and asks for none beside it)
    named([&](const Fact<std::wstring>& s, bool ally) { w = std::max(w, RowWide(p, lay, s.v, u) - (ally ? lay.g.iconWord + RangeCol(lay, u) : 0.0f) + corner); });
    if (!m.allies.empty())
        w = std::max(w, WidthAs(p, kRolePanelTitle, L"ALLIES", kAllyTitle * u) + PanelGaps(p, u).column + WidthAs(p, kRoleStatus, AlliesWord(m), kAllyTitle * u));
    const float ask = p.Base().Ceil(w + 2 * in0), most = ListMost(m, row, e, in, p, u), wide = scope ? most : std::min(most, ask);
    hold.asked = ask;
    return tr.Put(key, wide, ask);
}
// its bare form's (ElementOut::bare): the living cue's one row, as wide as its name asks; an unknown name keeps its stand-in
// word's room ("NAME")
float CueWidth(const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, const ListRows& lay)
{
    const std::vector<Contact>& cue = CueKept(e);
    Hash h;
    h.F(row.w).F(row.cap).F(lay.H).I(static_cast<int64_t>(cue.size()));
    for (const Contact& r : cue)
        h.Fact(r.id).Fact(r.name);
    Trim& tr = Holds(e).trimBare;
    const uint64_t key = TrimKey(h, p, u, in);
    float kw = 0, kh = 0;
    if (tr.Find(key, kw, kh))
        return kw;
    const float in0 = PanelGaps(p, u).inset, full = row.w * u, ya = lay.RowTop(0, u);
    const std::vector<P> outline = p.Outline(0, 0, full, lay.H);
    float w = 0;
    for (const Contact& r : cue)
        w = std::max(w, RowWide(p, lay, r.name.Has() ? r.name.v : r.name.IsUnknown() ? L"NAME" : L"", u) + CornerIn(p, outline, full, ya, ya + lay.rowH, in0));
    return tr.Put(key, std::min(RowMost(row, p, u), p.Base().Ceil(w + 2 * in0)), lay.H); // (its cap as the list's)
}
// ... and its name's room in that width: what CueWidth charges it, the other way round
float CueRoom(Painter& p, const Row& row, const ListRows& lay, float wide, float u)
{
    const float in0 = PanelGaps(p, u).inset, full = row.w * u, ya = lay.RowTop(0, u);
    return wide - 2 * in0 - lay.nameX - NameEndIn(lay, u) - CornerIn(p, p.Outline(0, 0, full, lay.H), full, ya, ya + lay.rowH, in0) + 0.01f * p.Base().s;
}
void HoldHits(const Model& m, HitHold& h)
{
    const double now = m.given.t;
    if (!(now >= h.t)) // (the clock went back, or the first frame: nothing held from before)
        h.n = 0;
    h.t = now;
    for (const Contact& r : m.contacts)
    {
        if (!(r.id.Has() && r.hitting.Has() && r.hitting.v))
            continue;
        int i = 0;
        while (i < h.n && h.id[i] != r.id.v)
            ++i;
        if (i == h.n)
        {
            if (h.n == HitHold::kMax) // (full: the oldest hit gives its place)
            {
                i = 0;
                for (int j = 1; j < h.n; ++j)
                    i = h.last[j] < h.last[i] ? j : i;
            }
            else
                ++h.n;
            h.id[i] = r.id.v;
        }
        h.last[i] = now;
    }
}
// ---- A ROW'S FLASH: the attacker's, red at each hit and back to the ship's own standing colour (OW 877 "on a temporal
// spectrum between the target friendliness color and the action itself", 884 "Level 3: plus a sweep", 901 by the damage); a
// new hostile's, white-blue (OW 956 "Its own moment"). The approved clip's numbers (flighthud_exp v6, mockups_v6.py fx_at,
// flash_fx): whole for 0.1 s and gone by 0.7; white-hot for two frames and out by the fourth; the colour back to the ship's
// own by 0.4 s; its frame bursting outward in 0.3 s; a bright line along the row in 0.2 s, hard in front, a trail behind; a
// damped kick sideways; every hit its own flash, however many. Since 19 Dec (OW 2294) a hit's is the row's outline alone: its
// light, the line along it and the frame, which grows past the row's ends, never up or down.
// Its box is painted white once, when it starts, under the words (the light layer), and its light is a sheet of the light map
// a row: nothing is sent again while it runs. The words do not move with the kick: they stay readable
constexpr float kRowHold = 0.1f, kRowBack = 0.7f, kRowOwn = 0.4f, kRowHot = 0.067f, kRowBurst = 0.3f, kRowSweep = 0.2f, kRowKickU = 16, kRowWeakest = 0.35f;
// who fires at us (RowShot): a round's flight along the row (s), its burst's flare after a hit (s), the burst's share while only
// held (Hitting), a round's light behind the name (its standing's colour, far darker than the range's white: a red name reads on
// it) and behind the range, its length and thickness (u), the reach of a burst and of a round gone past outside the panel's edge
// (base px, one at every HUD size: layout.tsv's movement prompts stand past it), a burst's half height (u: inside its row), the
// light of a round gone past between two rounds, two rounds nearer than this are one (s: the same volley, a frame's rounding)
constexpr float kShotFlight = 0.38f, kBurstFlare = 0.3f, kBurstHeld = 0.75f, kShotBehindName = 0.1f, kShotBehind = 0.28f, kShotLong = 46, kShotThick = 4, kBurstOut = 35, kBurstHalf = 18, kPastHeld = 0.45f;
constexpr double kShotApart = 0.04;
// a new hostile's row's light from its top to a u under its name's letters, of the light under them: the name keeps its own colour
// (OW 2179) and still reads; the light's rows down the row (enough for the line's edges: about 3 px at 1080)
constexpr float kRowUnder = 0.08f;
constexpr int kRowLightRows = 16;
// a name's descenders under its capitals' foot (of the capitals' height: the font's p g y)
constexpr float kInkFoot = 0.25f;
constexpr float kNewSweep = 0.35f; // (a new hostile's line along its row; its colour and light: h2_newcomer.h)
// a ship said to be hitting us with no loss told (the bench's still facts): a new flash this often. Every loss flashes as it comes
constexpr float kRowAgain = 0.35f;
void StepCalls(const Model& m, HitHold& h)
{
    const double now = m.given.t;
    if (now == h.callsT) // (the same frame's keys once more: an atlas that grew)
        return;
    if (!(now >= h.callsT)) // (a clock gone back)
        for (HitHold::Call& c : h.calls)
            c = HitHold::Call();
    h.callsT = now;
    for (const Contact& r : m.contacts)
    {
        if (!r.id.Has() || !r.id.v || !Listed(r))
            continue;
        HitHold::Call* c = const_cast<HitHold::Call*>(h.CallOf(r.id.v));
        if (!c)
        {
            c = &h.calls[0]; // (the one longest unseen gives its place)
            for (HitHold::Call& o : h.calls)
                if (o.seen < c->seen)
                    c = &o;
            *c = HitHold::Call(), c->id = r.id.v;
        }
        c->seen = now;
        const bool hitting = r.hitting.Has() && r.hitting.v;
        if (hitting && (!c->hitting || (r.loss.Has() && r.loss.v > 0) || now - c->hitAt >= kRowAgain))
        {
            // (its strength: what it took lately, leaking away over 2 s, through the arch's one hit curve - HudTint's rule)
            const float since = static_cast<float>(now - c->hitAt);
            c->loss = (since < 10 ? c->loss * expf(-since / 2.0f) : 0.0f) + (r.loss.Has() ? std::max(0.0f, r.loss.v) : 0.0f);
            c->k = reticleview::RimStrength(c->loss), c->hitAt = now;
        }
        c->hitting = hitting;
        if (r.shotAge.Has() && r.shotAge.v >= 0) // (a round later than the newest one known: one more)
        {
            const double at = now - r.shotAge.v;
            if (at > c->shot[(c->shots + HitHold::Call::kShots - 1) % HitHold::Call::kShots] + kShotApart)
                c->shot[c->shots % HitHold::Call::kShots] = at, ++c->shots;
        }
    }
}
// each row's letters a step on their way to the size its plan gives them, by the glide its panel's edges and rows go by (h2_grow.h; OW 2530):
// at once with the motion reduced or off, for a row that was not there, and where the clock stands or was away
void StepLetters(const Model& m, const ElementOut& e, HitHold& h, const int* idx, int n, int all)
{
    const double dt = m.given.t - h.lettersT;
    const bool moves = e.life && e.life->moves && dt > 0 && dt < 1;
    HitHold::Letters were[kListMost];
    std::copy(std::begin(h.letters), std::end(h.letters), were);
    for (int i = 0; i < kListMost; ++i)
    {
        HitHold::Letters& now = h.letters[i];
        now = {};
        if (i >= all || !RowOf(m, e, idx, n, i).id.Has())
            continue;
        now.id = RowOf(m, e, idx, n, i).id.v, now.lesser = h.plan.lesser[i];
        const float to = now.at = now.lesser ? 1.0f : 0.0f;
        const auto was = std::find_if(std::begin(were), std::end(were), [&](const HitHold::Letters& o) { return o.id == now.id; });
        if (!now.id || was == std::end(were))
            continue;
        if (dt == 0 && was->lesser == now.lesser) // (the same frame's keys once more: an atlas that grew)
            now.at = was->at, now.speed = was->speed;
        else if (float at = was->at, speed = was->speed; moves)
        {
            uiease::Glide(at, speed, to, static_cast<float>(dt));
            if (fabsf(at - to) > 0.05f)
                now.at = at, now.speed = speed;
        }
    }
    h.lettersT = m.given.t;
}
// a row's flash now: the ages of its two flashes (-1: over)
void RowAges(const ElementOut& e, const Contact& r, const HitHold& h, double now, float& hit, float& fresh)
{
    const HitHold::Call* c = r.id.Has() ? h.CallOf(r.id.v) : nullptr;
    const double a = c ? now - c->hitAt : 1e9;
    hit = a >= 0 && a < kRowBack ? static_cast<float>(a) : -1, fresh = r.id.Has() && e.newcomers ? e.newcomers->Age(r.id.v, now) : -1.0f;
}
bool Hitting(const Contact& r, const HitHold& h, double now)
{
    return r.id.Has() ? h.Held(r.id.v, now) : r.hitting.Has() && r.hitting.v;
}
// a row's fire mark: 2 hitting us (the hold), 1 firing at us, 0 none
int Fire(const Contact& r, const HitHold& h, double now) { return Hitting(r, h, now) ? 2 : r.firing.Has() && r.firing.v ? 1 : 0; }
int RowRank(const ElementOut& e, const Contact& r, const Fact<uint32_t>& target, double now)
{
    return target.Has() && r.id.Has() && r.id.v == target.v ? 0 : Fire(r, Holds(e), now) ? 1 : 2;
}
} // namespace

// whether its rows and tabs take a click: woken by itself in calm, none from who steers by the mouse (h2_wake.h)
static bool ListClicks(const Model& m)
{
    float x = 0, y = 0;
    return !CalmWakes(m) || !m.input.device.Has() || m.input.device.v != kDeviceKeys || FreePointer(m, x, y);
}

void KeysList(const Model& m, const ElementOut& e, Hash& k, Hash& w, Hash& l)
{
    l.I(ListClicks(m)); // (its boxes are made with each paint: PaintList)
    LbFaceKey(m, k); // (the LB layer's face in the header)
    HitHold& h = Holds(e);
    HoldHits(m, h); // (the keys run once a frame before the paint: the hold moves on here)
    StepCalls(m, h);
    // (the threat scope's room over it, and whether that room opens or closes now - PaintList's scopeMoves: painted once more when
    // it has, so the frame's head line and the rows' names for the glide are the standing ones again)
    k.F(h.scopeWas).I(m.given.t >= h.scopeAt && m.given.t - h.scopeAt < kScopeMoveS);
    int idx[16];
    int all = 0;
    const int n = ListRowsAt(m, e, idx, all);
    StepLetters(m, e, h, idx, n, all);
    k.I(e.bare).I(all - n); // (no panel under the cue's bare row; the allies' rows)
    k.I(h.plan.gives.tabs).I(h.plan.gives.foot).F(h.plan.gives.px), w.I(h.plan.gives.tabs).I(h.plan.gives.foot).F(h.plan.gives.px);
    if (all > n || h.plan.head) // (their heading: AlliesHead)
        k.I(n).I(static_cast<int64_t>(m.allies.size())).I(StandingRgb(m.travel.colours, kFriendly));
    w.I(all).S(CountWord(m));
    w.Fact(m.target.id).Fact(m.hostiles).Fact(m.input.targets.glyph).Fact(m.input.targets.key).Fact(m.input.family).I(n).I(e.bare);
    if (TabsOn(m)) // (the tabs: which one is lit, which one's name shows)
    {
        w.I(0x5442).I(TabLit(m)).I(TabShown(m, h));
        if (const int hv = TabHovered(m, h); TabPulses(hv >= 0, hv == TabLit(m), true)) // (the one under the pointer pulses: its colour this frame)
            w.I(0x5443).I(TabPulseRgb(TabPulsePhase(m.given.t)));
    }
    NameKeys(m, w); // (the rows' names in their standing's colour)
    for (int i = 0; i < all; ++i)
    {
        const int rowLines = h.plan.lines[i]; // (where this row and those under it stand)
        k.I(rowLines).I(h.plan.lesser[i]), w.I(rowLines).I(h.plan.lesser[i]).F(h.letters[i].at), l.I(rowLines).F(h.letters[i].at);
        const Contact& r = RowOf(m, e, idx, n, i);
        k.Fact(r.id); // (whose row it is: PaintList names each for the glide)
        w.Fact(r.foe).Fact(r.id).Fact(r.name).Fact(r.attitude).Fact(r.kind).Fact(r.arch).I(static_cast<int>(r.range.k));
        // (who fires at us: its row's shots, RowShot - a flip leaves the words; they fly with the motion full, each frame)
        const int fire = Fire(r, h, m.given.t);
        l.Fact(r.range).I(fire).Fact(r.shield).Fact(r.hull);
        if (fire && m.given.motion == 0)
            l.F(static_cast<float>(m.given.t));
        k.I(static_cast<int>(r.shield.k)).I(static_cast<int>(r.hull.k)); // (which meters it has: their cells stand in the kept block)
        float hit = -1, fresh = -1;
        RowAges(e, r, h, m.given.t, hit, fresh);
        l.F(hit).F(fresh); // (its flash: its light written each frame it runs, RowFlash)
    }
    // (the rest of its kept block, the panel, is its place's and the look's alone: Frame::Build's part of the key)
}

// The list's blocks (h2_kinds.h KindFns::words): the panel in the kept block; the header and the rows - all the panel
// says, the held row's marks and every row's tier move with the target - in the words block, drawn after the panel; each
// row's light (who fires at us, a hit, a newcomer) and its range in slots of their own (PaintList)
namespace
{
// where the list's parts stand (PaintList's, for ListWords)
struct ListAt
{
    float u, x0, y0, x1, y1, in, cx0, cx1;
    ListRows lay;
    std::vector<P> outline; // (the range columns kept, HitHold::rangeX)
    const int* idx;
    int n, all; // (its contacts' rows, and with the allies': RowOf; RowEnds' one range column)
};
// WHERE A ROW'S PARTS STAND (px), for whatever draws in it or over it: the row's box, its words' line, its columns
struct RowPlace
{
    float x0, x1, ya, yb; // the content's ends; the row's top and foot
    float yc, lineTop;    // the words' line's middle; where its letters' em box starts (held: in the held row's voice)
    float nx, rx;         // the names' column, the range's right end (and the meters')
    float ne;             // a name's end at most: icon-word before the range's column (NameEndIn)
    float px, ny;         // a name's size, and its line's top on the range's baseline
    float inkB;           // its letters' ink's foot: the capitals' and the descenders' under it (a lit row's light low to it: RowFlash)
    float barY;           // the shield meter's top; the hull's is drawnH + drawnGap under it
    float mx0, mx1;       // the meters' ends: under the name's start to the range's end (design B)
    int lines = 1;        // its name's lines
};
// a name's line's top in letters `px` high, their capitals' foot on the row's own letters'
float NameTop(Painter& p, const Cap& own, float lineTop, bool held, float px) { return lineTop + own.foot - CapOf(p, held ? kRoleListHeld : kRoleListRow, px).foot; }
RowPlace PlaceOf(Painter& p, const ListAt& a, const HitHold& kept, int i, bool held)
{
    const ListRows& lay = a.lay;
    const Cap& cap = held ? lay.held : lay.row;
    RowPlace r;
    r.x0 = a.cx0, r.x1 = a.cx1, r.ya = a.y0 + lay.RowTop(i, a.u), r.yb = r.ya + lay.rowH + lay.More(i);
    r.yc = r.ya + lay.lineH / 2, r.lineTop = r.yc - (cap.top + cap.foot) / 2;
    r.nx = a.cx0 + lay.nameX, r.rx = kept.rangeX[i];
    // (design B: the range's column at the right, a name ending icon-word before it - no chevrons between since 18 Dec 17:59:
    // the row's shots say who fires and who hits, RowShot; the two meter lines under the line, the name's start to the
    // range's end)
    r.ne = r.rx - RangeCol(lay, a.u) - lay.g.iconWord;
    r.mx0 = r.nx, r.mx1 = kept.meterX[i], r.barY = r.ya + lay.lineH + lay.More(i) + lay.barDrop;
    // (a screen px clear of the descenders as drawn, and of the next row's name, whose px comes first: every name has a top, few
    // a tail)
    const float clear = roundf(r.lineTop + lay.More(i)) + ceilf(lay.drawnFoot) + 1;
    const float next = roundf(r.lineTop + lay.More(i) + lay.rowH + lay.rowGap) + floorf(lay.drawnTop) - 1 - 2 * lay.drawnH - lay.drawnGap;
    r.barY = std::min(std::max(roundf(r.barY), clear), next);
    r.px = kListRow * a.u, r.ny = r.lineTop;
    r.inkB = r.lineTop + cap.foot + lay.More(i) + kInkFoot * cap.H(); // (its last line's)
    r.lines = i < 0 || i >= kListMost ? 1 : std::max(1, lay.plan.lines[i]);
    if (i >= 0 && i < kListMost && lay.plan.lesser[i]) // (its letters a step smaller, on the range's baseline)
        r.px = lay.plan.gives.px, r.ny = NameTop(p, cap, r.lineTop, held, r.px);
    return r;
}
// a contact's name as it stood at the size its letters leave (StepLetters): its lines, where the first one stands and how much of it is
// left, 1 .. 0; no line: they stand
struct NameForm
{
    std::vector<std::wstring> lines;
    float px = 0, top = 0, step = 0, light = 0;
};
NameForm LeavingName(Painter& p, const ListAt& a, const HitHold& kept, const Contact& r, int i, bool held, const RowPlace& at)
{
    NameForm f;
    const float gone = i < a.n && i < kListMost ? kept.letters[i].at : 0.0f;
    if (!(gone > 0 && gone < 1) || !r.name.Has())
        return f;
    const bool lesser = a.lay.plan.lesser[i];
    const float soft = 0.05f * p.Base().s;
    f.px = lesser ? kListRow * a.u : LesserPx(p, a.u), f.step = a.lay.more * f.px / at.px, f.light = lesser ? 1 - gone : gone;
    f.top = NameTop(p, held ? a.lay.held : a.lay.row, at.lineTop, held, f.px);
    f.lines = NameLines(p, r.name.v, f.px, at.ne - at.nx + soft, at.rx - at.nx + soft);
    return f;
}
// ... in a slot of its own while it goes, where the name breaks otherwise now: with its row, whole, fading (the row's words come in: ListWords)
void NameGoes(Ctx& c, const ListAt& a, const HitHold& kept, const Contact& r, int i, bool held, const RowPlace& at)
{
    const NameForm f = LeavingName(c.p, a, kept, r, i, held, at);
    if (f.lines.empty() || f.lines == NameLines(c.p, r.name.v, at.px, at.ne - at.nx + 0.05f * c.p.Base().s, at.rx - at.nx + 0.05f * c.p.Base().s, at.lines))
    {
        c.Own(1);
        return;
    }
    Hash h;
    h.I(0x4E47).S(r.name.v).Fact(r.attitude).I(held).F(at.nx).F(f.top).F(f.px).F(f.step).I(static_cast<int64_t>(f.lines.size())).I(static_cast<int64_t>(c.lookKey));
    NameKeys(c.m, h);
    Lists* const out = c.Own(h.h, f.light);
    c.e.slots[c.e.slotsUsed - 1].row = at.ya + 1;
    if (!out)
        return;
    Painter q = c.p.With(*out);
    q.Into({c.e.x0, c.e.y0, c.e.x1, c.e.y1});
    RoleAs vo(q, held ? kRoleListHeld : kRoleListRow);
    for (size_t k = 0; k < f.lines.size(); ++k)
        NameWord(q, c.m, r.attitude, r.name, at.nx, f.top + static_cast<float>(k) * f.step, f.lines[k], f.px, "la", held ? 1.0f : 0.86f);
    if (!q.ok)
        c.p.ok = false, c.p.why = q.why;
}
// row i's right ends (px): its range column's (`range`) and its meters' (`meter`), RangeEnd in from the content's right end,
// each moved in only where a cut corner reaches ITS OWN band. The words' lines (each a capital and its descenders) are one
// column from the first row's top to the last row's descenders: where the foot's corner reaches the last row's words, every
// row's range stands as far in, so a name is cut at the same length on every row (OW 2114-2117: no outliers) and the ranges
// stand in one straight column. The meters under each line keep clear of the corner in their own band, so the corner takes
// from the foot row's meters, never from its name. The same held or not, so the meters' cells stand still when the target
// moves to it
void RowEnds(Painter& p, const ListAt& a, int i, float& range, float& meter)
{
    const ListRows& lay = a.lay;
    const int end0 = std::max(i, a.all - 1); // (the last row)
    const float top = a.y0 + lay.RowTop(i, a.u), line = top + lay.lineH + lay.More(i) + lay.barDrop, foot = top + lay.rowH + lay.More(i), gap = RangeEnd(lay, a.u);
    const float first = a.y0 + lay.RowTop(0, a.u), last = a.y0 + lay.RowTop(end0, a.u) + lay.lineH + lay.More(end0) + lay.barDrop;
    // (its gap to the row's end kept where the corner moves that end in: the held row's right bracket stands in that gap, 1 px
    // clear of the words - the maintainer's breathing rule; HUDSPACE build, lead 05:50)
    auto end = [&](float y0, float y1) { return std::min(p.KeepIn(a.outline, a.cx1 - gap, y0, y1, a.in, -1), p.KeepIn(a.outline, a.cx1, y0, y1, a.in, -1) - gap); };
    range = end(first, last), meter = std::min(range, end(line, foot));
}
// a row's icon in `rgb`, its middle at `x`; false: the row has no picture
bool RowIcon(Painter& p, const FrameIn& in, const Contact& r, float x, const RowPlace& at, const ListRows& lay, uint32_t rgb, float size = 0)
{
    int id = 0;
    const Picture* icon = IconOf(in, r, id);
    return icon && icon->lit > 0 && p.Pic(id, icon, x, (at.ya + at.yb) / 2, (size > 0 ? size : lay.icon) / icon->lit, kFamFrame, kPicAsset, &rgb);
}
// whose a row's ship is, by shape as the marks in view say it (h2_marks.cpp PaintMarks: a hostile's corners cut, a friend's two lower
// ones, a neutral's none), so no row rests on its colour alone (OW 2065, colour-blind)
void StandingCorners(Painter& p, float x, float y, float r, int attitude, uint32_t rgb)
{
    if (attitude != kHostile && attitude != kFriendly)
        return;
    Look k = p.LookOf();
    k.fam[kFamOwn1][0] = k.fam[kFamOwn1][1] = rgb;
    Painter q = p.With(k);
    const float arm = std::max(3.0f, 0.3f * r), w = std::max(1.0f, 1.4f * p.U());
    for (const P c : {P{-1, -1}, P{1, -1}, P{1, 1}, P{-1, 1}})
    {
        const P at{x + c.x * r, y + c.y * r}, along{at.x - c.x * arm, at.y}, up{at.x, at.y - c.y * arm};
        if (attitude == kHostile)
            q.SoftLine({along, up}, 0, w, kFamOwn1, 0.2f, 1, p.Out().v[kLInk]);
        else if (c.y > 0)
            q.SoftLine({along, at, up}, 0, w, kFamOwn1, 0.2f, 1, p.Out().v[kLInk]);
    }
}
// THE ALLIES AT ITS FOOT: their heading, a line over it - in the kept block: it says nothing of the target nor of a row
void AlliesHead(Painter& p, const Model& m, const ListAt& a)
{
    const ListRows& lay = a.lay;
    const float u = a.u, top = a.y0 + lay.FootTop(u), foot = a.y0 + lay.RowTop(lay.n, u) - lay.g.row, mid = (top + foot) / 2, lineY = top - lay.g.iconWord;
    const float xl = p.KeepIn(a.outline, a.cx0, top, foot, a.in, 1), xr = p.KeepIn(a.outline, a.cx1, top, foot, a.in, -1);
    if (lay.n > 0)
        p.Line({{a.cx0, lineY}, {a.cx1, lineY}}, 1.5f, kFamFrame, p.Quiet(0.8f), p.QuietGlow(0.3f), p.QuietGlow(0.4f));
    const Cap title = CapOf(p, kRolePanelTitle, kAllyTitle * u);
    {
        RoleAs vo(p, kRolePanelTitle);
        p.Title(xl, mid - (title.top + title.foot) / 2, L"ALLIES", kAllyTitle * u, "la", 0.8f);
    }
    RoleAs vo(p, kRoleStatus);
    p.WordIn(StandingName(m.travel.colours, kFriendly), false, xr, mid - (lay.ally.top + lay.ally.foot) / 2, AlliesWord(m), kAllyTitle * u, "ra", 1.0f);
}
// the header (`i` -1) or row i's words and marks into the words block (`c`: Ctx::Words); a row's range column and icon kept
void ListWords(Ctx& c, const ListAt& a, int i)
{
    Painter& p = c.p;
    const Model& m = c.m;
    const ListRows& lay = a.lay;
    const std::vector<P>& outline = a.outline;
    const float u = a.u, in = a.in, cx0 = a.cx0, cx1 = a.cx1;
    HitHold& kept = Holds(c.e);
    const float headTop = a.y0 + in, headMid = headTop + lay.headH / 2;
    if (i < 0)
    {
        bool unk = false;
        const std::wstring key = KeyWord(m.input.targets, unk), hw = CountWord(m);
        if (unk)
            c.Unknown("input.targets.glyph");
        const float kx = p.KeepIn(outline, cx0, headMid - lay.chipH / 2, headMid + lay.chipH / 2, in, 1);
        float w = -10 * u;
        std::optional<InDrawer> face; // (LB's filter in TARGETS' place: the two cross, h2_grow.h)
        face.emplace(p.Out(), &Lists::face);
        // (the LB layer's face, h2_lb.h LbListHead: the filter chord's chip and its words in TARGETS' place)
        int lbGlyph = -1;
        std::wstring lbWord, lbShort;
        Binding lbKey;
        if (LbListHead(c.in, m, lbGlyph, lbWord, lbShort))
            lbKey.glyph.Set(lbGlyph);
        const Binding& hk = lbGlyph >= 0 ? lbKey : m.input.targets;
        const std::wstring hkw = lbGlyph >= 0 ? GlyphWord(lbGlyph) : key;
        if (!hkw.empty() && !ButtonChip(p, c.in, m, hk, kx, headMid - lay.chipH / 2, true, w))
            w = p.Chip(kx, headMid - lay.chipH / 2, hkw, kFamKeyGrey);
        {
            RoleAs vo(p, kRolePanelTitle);
            std::wstring title = L"TARGETS";
            if (lbGlyph >= 0) // (the ladder: "FILTER kind" where it fits before the count, else the kind alone)
            {
                const float room = cx1 - (kx + 10 * u + w) - (!hw.empty() ? p.Width(L"88 HOSTILE", kListTitle * u) + 20 * u : 0);
                title = p.Width(lbWord, kListTitle * u) <= room ? lbWord : lbShort;
            }
            // (no room for it beside the count: the count, which says what the rows cannot, and the key stay)
            const float count = !hw.empty() ? WidthAs(p, kRoleStatus, hw, kListTitle * u) + 2 * Painter::kStatusOver * u : 0;
            kept.titleEnd = kx + 10 * u + w; // (the header's left part ends there: PaintList's glide column)
            if (kx + 10 * u + w + p.Width(title, kListTitle * u) + 2 * u <= cx1 - count)
                p.Title(kx + 10 * u + w, headMid - (lay.title.top + lay.title.foot) / 2, title, kListTitle * u, "la", lbGlyph >= 0 ? 1.0f : 0.8f),
                    kept.titleEnd += p.Width(title, kListTitle * u);
        }
        face.reset(), c.e.whose = lbGlyph >= 0 ? Hash().I(lbGlyph).S(lbWord).h : 1;
        if (m.hostiles.IsUnknown())
            c.Unknown("hostiles");
        if (!hw.empty())
        {
            RoleAs vo(p, kRoleStatus);
            // (its lines reach kStatusOver past the word's ends: their right end on the content's)
            const float sx = p.KeepIn(outline, cx1, headTop, headTop + lay.headH, in, -1) - Painter::kStatusOver * u;
            p.Status(sx, headMid - (lay.st.top + lay.st.foot) / 2, hw, kListTitle * u, true, NAN, CalmWakes(m) ? kFamFrame : kColTint); // (in range is no alarm: the frame's colour)
        }
        if (lay.tabH > 0) // (the filter tabs under it)
        {
            const float ya = a.y0 + lay.TabsTop(u), xl = p.KeepIn(outline, cx0, ya, ya + lay.tabH, in, 1), xr = p.KeepIn(outline, cx1, ya, ya + lay.tabH, in, -1);
            const TabCells t = ListTabs(p, lay, xl, xr, u);
            const int shown = TabShown(m, kept);
            // (the name and the bar under it on the icons' middle)
            const float bar = std::max(1.0f, roundf(kTabBar * u)), drop = kTabBarDrop * u, yCap = roundf(ya + (lay.tabIcon - lay.tab.H() - drop - bar) / 2);
            const float lineTop = yCap - lay.tab.top, barY = roundf(yCap + lay.tab.H() + drop);
            RoleAs vo(p, kRoleTabName); // (the names' role: its own smallest under the floors, where they must be - TabNamePx)
            const int hovered = TabHovered(m, kept);
            for (int k = 0; k < kFilters; ++k)
            {
                const bool lit = TabLit(m) == k;
                const float mid = t.x[k] + t.w[k] / 2;
                const int id = PicId(kPicFilter, k);
                if (const Picture* pic = PictureOf(c.in, id); pic && pic->lit > 0) // (the others' at 0.55 of the look's white)
                {
                    const bool hand = TabPulses(k == hovered, lit, true); // (under the pointer: the game's filter button pulses, h2_iconcell.h)
                    const uint32_t wh = p.LookOf().white;
                    const uint32_t rgb = hand ? TabPulseRgb(TabPulsePhase(m.given.t))
                                              : ((wh >> 16 & 0xFF) * 55 / 100) << 16 | ((wh >> 8 & 0xFF) * 55 / 100) << 8 | (wh & 0xFF) * 55 / 100;
                    size_t from[kLayers];
                    TabPic(p, id, pic, mid, ya + lay.tabIcon / 2, lay.tabIcon / pic->lit, lit ? kFamGroup : kFamFrame, lit ? nullptr : &rgb, hand, from);
                }
                if (k != shown) // (one name: the hovered tab's, else the picked one's, at the row's right end)
                    continue;
                const float nw = p.Word(xr, lineTop, TabWord(k), lay.tabPx, "ra", lit ? 1.0f : 0.86f, lit ? 10 + kFamGroup : 0);
                if (lit) // (the docked windows' picked tab's bar: h2_iconcell.cpp's current cell)
                    p.Fill({{xr - nw, barY}, {xr, barY}, {xr, barY + bar}, {xr - nw, barY + bar}}, kFamGroup, 0, 0.95f, p.Out().v[kLInk]);
            }
        }
        return;
    }
    char path[48];
    const int* idx = a.idx;
    {
        const Contact& r = RowOf(m, c.e, idx, a.n, i);
        const char* const of = i < a.n ? "contacts" : "allies";
        const bool held = m.target.id.Has() && r.id.Has() && r.id.v == m.target.id.v;
        RoleAs vo(p, held ? kRoleListHeld : kRoleListRow);
        const Cap& cap = held ? lay.held : lay.row;
        RowEnds(p, a, i, kept.rangeX[i], kept.meterX[i]); // (its range's column and its meters, each clear of a corner in its band)
        const RowPlace at = PlaceOf(p, a, kept, i, held);
        const float ya = at.ya, yb = at.yb, yc = at.yc, lineTop = at.lineTop, nx = at.nx, rx = at.rx;
        // (the row's ends, moved in by a corner it reaches: the held row's marks)
        const float xl = p.KeepIn(outline, cx0, ya, yb, in, 1), xr = p.KeepIn(outline, cx1, ya, yb, in, -1);
        {
            // its icon (the maintainer, 10 Dec: "that icon to the target's left ... each target's icon represents the type of ship/solar
            // it is"): its own outline from above in its standing's colour; not given: the hostile's arrow, as before it had one
            uint32_t rgb = p.LookOf().white;
            if (r.attitude.Has() && r.attitude.v >= kNeutral && r.attitude.v <= kFriendly)
                rgb = OwnFloor(StandingRgb(m.travel.colours, r.attitude.v));
            // (its gap to the name as the arms' to the arrow: 1 px at 800x600 at least. The held row's icon whole, at every row's
            // size, in its box: the bar's gap and a picture's own soft edge (1 px) left of it - measured, the bench's pictures at
            // nine screens x three sizes -, the name right of it: ListLayout's nameX keeps that room. "Whole Icon", OW 2116)
            const float iconGap = MarkArmGap(p, u);
            const float iconS = lay.icon, iconMid = (held ? xl + kMarkBar * u + iconGap + IconSoft(p) : std::min(xl + 8 * u, nx - lay.icon - iconGap)) + lay.icon / 2;
            kept.iconX[i] = iconMid, kept.iconS[i] = iconS;
            const float arrowX = std::min(xl + kMarkArrowAt * u, nx - kMarkArrowW * u - MarkNameGap(p)); // (its gap before the name: MarksNeed)
            const bool drewIcon = RowIcon(p, c.in, r, kept.iconX[i], at, lay, rgb, iconS);
            if (!drewIcon && r.attitude.Has() && r.attitude.v == kHostile)
                p.Mark(arrowX, yc, kMarkArrowHalf * u);
            else if (r.attitude.Has()) // (no icon: a friend's two corners in the arrow's place)
                StandingCorners(p, drewIcon ? kept.iconX[i] : arrowX, drewIcon ? (ya + yb) / 2 : yc, drewIcon ? iconS / 2 : kMarkArrowHalf * u, r.attitude.v, rgb);
            if (r.attitude.IsUnknown())
                snprintf(path, sizeof path, "%s[%d].attitude", of, idx[i]), c.Unknown(path);
            if (held) // (px4_panels.cpp List state 1: the held row's ink bars, its icon in its arrow's place; its 2 u lines' ink inside the row)
            {
                const float h = 1 * u, arm = std::max(4 * u, std::min(12 * u, xr - rx - 3 * u)); // (its right arms end before the range and the meters)
                // (the box's arms end their gap before the arrow's place, 4 u long at least: MarksNeed)
                float bar = xl + kMarkBar * u, armEnd = std::min(bar + kMarkArmMost * u, std::max(bar + kMarkArmLeast * u, arrowX - MarkArmGap(p, u)));
                if (drewIcon) // (the arms end their gap before the whole icon, never over it)
                    armEnd = std::min(armEnd, kept.iconX[i] - kept.iconS[i] / 2 - MarkArmGap(p, u));
                // (in the group chips' yellow, the selection's own colour - the white is the hit flash's: the maintainer, 18 Dec,
                // "Yellow bracket (Recommended)"; the bar, the arms and the right bracket as before)
                p.Line({{(xl + bar) / 2, ya}, {(xl + bar) / 2, yb}}, (bar - xl) / u, kFamGroup, 1.0f, kGlow.bar, 0.5f);
                if (p.LookOf().edge > 0) // (Dark Mode: one thin line round it in the bracket's place, as round every list's entry in hand)
                    p.EdgeLine({{bar, ya}, {xr, ya}, {xr, yb}, {bar, yb}}, kFamGroup, kPlateHandRim / p.LookOf().edge);
                else
                {
                    HandLight(p, {{bar, ya}, {xr, ya}, {xr, yb}, {bar, yb}}, 2 * u, 0.25f); // (as in every list, h2_winkit.h InHand: a trace of it, the name stands on the row's upper edge)
                    p.Line({{bar, ya + h}, {armEnd, ya + h}}, 2.0f, kFamGroup, 1.0f);
                    p.Line({{bar, yb - h}, {armEnd, yb - h}}, 2.0f, kFamGroup, 1.0f);
                    p.Line({{xr - arm, ya + h}, {xr - h, ya + h}, {xr - h, ya + 9 * u}}, 2.0f, kFamGroup, 1.0f);
                    p.Line({{xr - arm, yb - h}, {xr - h, yb - h}, {xr - h, yb - 9 * u}}, 2.0f, kFamGroup, 1.0f);
                }
            }
            else if (c.in.focus && r.id.Has() && r.id.v == c.in.focus->subject && c.in.focus->element == c.e.row->id)
            {
                // SELECTED, the pad's focus on this row (px4_panels.cpp List state 2; r10's NORDLANDER; the maintainer, 4 Dec
                // 18:50: "Draw SELECTED, yes."): a hollow triangle in the hostile colour (list.heavy: the list cursor keeps
                // its triangle; the game's hostile colour since OW 2520, h2_sight.h Suit), small at the row's end, before its icon, a thin line under the row in the frame's light, its
                // ends turned up
                p.Ring({{xl + u, yc - 6 * u}, {xl + 7.5f * u, yc}, {xl + u, yc + 6 * u}}, 1.8f, kFamHostile, 1.0f);
                const float yl = yb - 0.65f * u; // (its 1.3 u line's ink inside the row)
                p.Line({{xl + 5 * u, yl - 7 * u}, {xl + 5 * u, yl}, {xr - 5 * u, yl}, {xr - 5 * u, yl - 7 * u}}, 1.3f, kFamFrame, p.Quiet(0.9f), p.QuietGlow(1), p.QuietGlow(0.5f));
            }
            snprintf(path, sizeof path, "%s[%d].name", of, idx[i]);
            // (as the game names them: mixed case, the maintainer's 4 Dec 19:16 "Mixed case"; decided list.names.case)
            const std::wstring name = Said(c, r.name, path);
            // (EVERY NAME WHOLE: its lines, each `more` under the one before, as many as its row was planned for)
            // (an ally's: one line, whom he fights beside it or not at all: h2_allies.h AllyWords)
            const bool ally = i >= a.n;
            const float room = (ally ? rx : at.ne) - nx, mark = kFoeMark * u;
            const float foeW = ally && r.foe.Has() && !r.foe.v.empty() ? WidthAs(p, kRoleListRow, r.foe.v, kFoe * u) : 0;
            bool beside = false;
            const std::vector<std::wstring> lines = ally ? std::vector<std::wstring>{AllyWords(name, room, foeW > 0 ? foeW + 2 * mark + lay.g.column : 0, beside, [&](const std::wstring& s) {
                                                               return std::max(WidthAs(p, kRoleListHeld, s, at.px), WidthAs(p, kRoleListRow, s, at.px));
                                                           })}
                                                         : NameLines(p, name, at.px, room + 0.05f * p.Base().s, rx - nx + 0.05f * p.Base().s, at.lines);
            kept.nameEnd[i] = nx;
            // (on their way to another size, StepLetters: painted at theirs and drawn at the size between, about the first line's foot; where
            // the name breaks otherwise at that other size, coming in as those lines go: NameGoes)
            size_t from[kLayers];
            for (int l = 0; l < kLayers; ++l)
                from[l] = p.Out().v[l].size();
            const NameForm was = LeavingName(p, a, kept, r, i, held, at);
            const float grown = !was.lines.empty() && was.lines == lines ? 1 + (was.px / at.px - 1) * was.light : 1.0f;
            for (size_t k = 0; k < lines.size(); ++k)
            {
                kept.nameEnd[i] = std::max(kept.nameEnd[i], nx + std::min(k ? rx - nx : room, grown * p.Width(lines[k], at.px)));
                NameWord(p, c.m, r.attitude, r.name, nx, at.ny + static_cast<float>(k) * lay.more, lines[k], at.px, "la", held ? 1.0f : 0.86f);
            }
            if (grown != 1)
                for (int l = 0; l < kLayers; ++l)
                    for (size_t j = from[l]; j < p.Out().v[l].size(); ++j)
                    {
                        V& v = p.Out().v[l][j];
                        v.x = nx + (v.x - nx) * grown, v.y = lineTop + cap.foot + (v.y - lineTop - cap.foot) * grown;
                    }
            else if (!was.lines.empty())
                ScaleAlpha(p.Out(), 1 - was.light, from);
            if (r.name.IsUnknown()) // (its part: the name's room on the row)
                c.UnknownAt(path, {kPartName, nx, lineTop + cap.top, at.ne, lineTop + cap.foot, kFamIce, "NAME"});
            if (beside) // (whom he fights)
            {
                RoleAs foe(p, kRoleListRow);
                const Cap of1 = CapOf(p, kRoleListRow, kFoe * u);
                const float x = rx - foeW - 2 * mark;
                Look look = p.LookOf();
                look.fam[kFamOwn1][0] = look.fam[kFamOwn1][1] = OwnFloor(StandingRgb(m.travel.colours, kHostile));
                Painter q = p.With(look);
                q.SoftLine({{x, yc - mark}, {x + mark, yc}, {x, yc + mark}}, 0, std::max(1.0f, 1.6f * u), kFamOwn1, 0.2f, 1, p.Out().v[kLInk]);
                p.WordIn(StandingName(m.travel.colours, kHostile), false, rx, yc + cap.foot - (cap.top + cap.foot) / 2 - of1.foot, r.foe.v, kFoe * u, "ra", 0.86f);
            }
            if (i < a.n && r.range.IsUnknown()) // (its part: the range's room, set from the column's right end)
                snprintf(path, sizeof path, "contacts[%d].range", idx[i]),
                    c.UnknownAt(path, {kPartNumber, rx - p.Width(L"000m", kListRow * u), lineTop + cap.top, rx, lineTop + cap.foot, kFamIce, "RANGE"});
        }
    }
}
// row i's meters, the shield's and the hull's in the families the target card's have, the house's slant with them. Their empty cells
// stand in the kept block, what is lit in slots: a slot costs no draw of its own, where Meter's run of kept cells is one a meter.
// The cell the value stands in is a slot, made again when it moves by a quarter of one (that cell alone is sent), the whole ones
// behind it a slot for every five. None: no meter; unknown: none, said; both keep their slots, so the rows after them keep theirs
void RowMeters(Ctx& c, const ListRows& lay, const RowPlace& at, const Contact& r, int i, int contact)
{
    constexpr int kCells = 10, kSteps = 4, kRun = 5;
    const float gap = std::max(1.0f, roundf(1.5f * c.u)), high = lay.drawnH, slant = c.p.LookOf().cellSlant * high / kCardBarH;
    const struct
    {
        int fam;
        const Fact<float>* value;
        const char* what;
    } bars[2] = {{kFamShield, &r.shield, "shield"}, {kFamHull, &r.hull, "hull"}};
    for (int k = 0; k < 2; ++k)
    {
        const auto& b = bars[k];
        const float x0 = at.mx0, x1 = at.mx1, y = at.barY + k * (high + lay.drawnGap);
        const bool has = b.value->Has();
        std::vector<std::vector<P>> cells;
        auto cell = [&](int j) -> const std::vector<P>& {
            if (cells.empty())
                cells = BarCells(x0, y, x1 - slant, high, kCells, gap, slant);
            return cells[static_cast<size_t>(j)];
        };
        if (c.chrome && has)
        {
            c.p.CellBed({{x0 + slant, y}, {x1, y}, {x1 - slant, y + high}, {x0, y + high}});
            for (int j = 0; j < kCells; ++j)
                c.p.Fill(cell(j), b.fam, 0, 0.2f, c.e.kept.v[kLLight]);
        }
        else if (c.chrome && b.value->IsUnknown())
        {
            char path[48];
            snprintf(path, sizeof path, "%s[%d].%s", i < lay.n ? "contacts" : "allies", contact, b.what), c.Unknown(path);
        }
        const int lit = has ? static_cast<int>(ceilf(std::max(0.0f, std::min(1.0f, b.value->v)) * static_cast<float>(kCells * kSteps))) : 0; // (not none while any is left)
        const int whole = lit / kSteps, part = lit % kSteps;
        const Fact<uint32_t>& arch = k ? r.arch : r.shieldKey;
        const int64_t worn = has ? static_cast<int64_t>(BarKey(c.in, k, arch)) : 0;
        CellPattern pat; // (its ship's own equipment's: h2_barlook.h; asked once a slot of it is made again)
        int patted = -1;
        auto slot = [&](int from, int to, int steps) { // the cells from .. to-1, lit by so many of a cell's steps
            Hash h;
            h.I(0x4C4D).I(2 * i + k).I(from).I(to).I(steps).F(x0).F(x1).F(y).F(high).I(static_cast<int64_t>(c.lookKey)).I(worn);
            Lists* const out = c.Own(to > from ? h.h : 1);
            if (!out || to <= from)
                return;
            Painter q = c.p.With(*out);
            q.Into({c.e.x0, c.e.y0, c.e.x1, c.e.y1});
            if (patted < 0)
                patted = BarPattern(c, k, arch, cell(0), "row " + std::to_string(i + 1), pat) ? 1 : 0;
            PatternAs as(q, patted ? &pat : nullptr);
            q.SetCellLight(Painter::kLightNone); // (the whole bar's one light: its own slot, below)
            for (int j = from; j < to; ++j)
            {
                q.SmallCell(cell(j), b.fam, out->v[kLCells], static_cast<float>(steps) / kSteps);
                q.PatternOver({cell(j)}, cell(j), out->v[kLInk], static_cast<float>(steps) / kSteps);
            }
            if (!q.ok)
                c.p.ok = false, c.p.why = q.why;
        };
        slot(whole, whole + (part ? 1 : 0), part);
        for (int from = 0; from < kCells; from += kRun)
            slot(from, std::min(whole, from + kRun), kSteps);
        Hash h;
        h.I(0x4C4C).I(2 * i + k).I(lit).F(x0).F(x1).F(y).F(high).I(static_cast<int64_t>(c.lookKey));
        if (Lists* const out = c.Own(lit > 0 ? h.h : 1); out && lit > 0)
        {
            Painter q = c.p.With(*out);
            q.Into({c.e.x0, c.e.y0, c.e.x1, c.e.y1});
            (void)cell(0);
            q.RowGlow(cells, static_cast<float>(lit) / kSteps, b.fam, out->v[kLCells]);
            if (!q.ok)
                c.p.ok = false, c.p.why = q.why;
        }
        if (Lists* const red = LowSlot(c, h.I(0x4C4F57).h, lit > 0 ? LowKey(r.id.Has() ? r.id.v : 0, k == 1) : 0))
            (void)cell(0), LowPaint(c, *red, cells, static_cast<float>(lit) / kSteps, b.fam);
    }
}
// row i's flash (RowAges) in slots of its own, its box between xl and xr, ya and yb: a hit's on its outline alone, never over a
// name; a new hostile's body too, its light low under the name's line (`place`: kRowUnder)
void RowFlash(Ctx& c, const Contact& r, const HitHold& h, int i, const RowPlace& place, float xl, float ya, float xr, float yb, float arm)
{
    float hit = -1, fresh = -1;
    RowAges(c.e, r, h, c.m.given.t, hit, fresh);
    const HitHold::Call* call = r.id.Has() ? h.CallOf(r.id.v) : nullptr;
    const int id = kLightRows + i;
    const float u = c.u;
    const LifeNow& life = *c.e.life; // (its motion and its strength)
    const float s = kRowWeakest + (1 - kRowWeakest) * (call ? call->k : 0.0f);
    auto ease = [](float t) { return t = std::max(0.0f, std::min(1.0f, t)), t * t * (3 - 2 * t); };
    auto out3 = [](float t) { return t = 1 - std::max(0.0f, std::min(1.0f, t)), 1 - t * t * t; };
    const bool moves = life.moves && hit >= 0;
    // (its kick: the outline springs out past the row's ends and back, never inward over the icon or the range)
    const float kick = moves ? kRowKickU * u * s * expf(-hit / 0.09f) * fabsf(cosf(6.2831853f * hit / 0.13f)) : 0;
    if ((hit < 0 && fresh < 0) || !c.light.Open(id, 72, kRowLightRows, kLightAll, LightPlace::Box(xl - kick, ya, xr + kick, yb)))
    {
        c.Own(1), c.Own(1), c.Own(1);
        return;
    }
    // ---- its light: the body, the edge, the frame that bursts (the sheet's three kinds)
    uint32_t own = 0xFFFFFF;
    bool named = false;
    NameRgb(c.m, r.attitude, r.name, own, named);
    // (every light of it at the flashes' share, LifeNow::fx: Flash's own, the hot, the sweep's line, the frame that bursts)
    const float red = s * life.Flash(hit, {kRowHold, kRowBack}), blue = life.Flash(fresh, kNewcomerFlash), more = life.force.flash;
    const float hot = moves ? s * std::max(0.0f, std::min(1.0f, 2 - hit / kRowHot)) * life.fx : 0.0f, burst = moves && hit < kRowBurst ? hit / kRowBurst : 1.0f;
    const Light white{1, 1, 1}, act = Blend(LightOfRgb(kAlarmRed), LightOfRgb(own), hit < 0 || life.still ? 0.0f : ease((hit - kRowHold) / (kRowOwn - kRowHold))), ice = LightOfRgb(kNewcomerRgb);
    // (the bright line: 7 u of it, hard in front, and a trail of 44, slowing toward the row's end)
    auto sweep = [&](float age, float over, float x) {
        const float t = age / over, d = (out3(t) - x) * (xr - xl) / u;
        return age < 0 || age >= over || !life.moves || d < 0 ? 0.0f : d < 7 ? 0.92f * (1 - 0.6f * t) : d < 44 ? 0.24f * (1 - t) : 0.0f;
    };
    c.light.Write(id, [&](int kind, float x, float v) {
        const float came = sweep(fresh, kNewSweep, x) * life.fx;
        // (its body: a new hostile's alone, low from its top to under its name's letters; its line passes whole)
        // (a texel's ramp starts at the one over it: on a row of more lines that reaches further)
        const float under = ya + v * (yb - ya) - (place.lines > 1 ? (yb - ya) / (kRowLightRows - 1) : 0.0f) <= place.inkB + u ? kRowUnder : 1.0f;
        if (kind == kLightGlass)
            return ice * (blue * 0.16f * more * under) + white * came;
        // (its edge: A HIT LIGHTS THE ROW'S OUTLINE AND NOTHING INSIDE IT - the maintainer, 19 Dec, OW 2294: "The flash only
        // touches the row's outline, so the name always stays readable"; before it the body's light and the line that sweeps)
        if (kind == kLightLine)
            return (act * (red + 0.4f * hot) + white * (0.5f * hot) + ice * blue) * more + white * (sweep(hit, kRowSweep, x) * s * life.fx + came);
        return Blend(act, white, 0.35f) * (s * (1 - burst) * more * life.fx);
    });
    // ---- its box, painted once round 0, 0, white: the body, the edge (2 u, 1 u off the letters and the meters) with a bar at its
    // left, and the frame that bursts
    // (its edge goes round the sides and the corners alone, as the held row's mark: the room between a row's meters and the next name
    // is their two px of air, no line's. Its arms lie `arm` high in half the gap over and under the row, and end before the names'
    // column and after the ranges')
    const float w = (xr - xl) / 2, h2 = (yb - ya) / 2, hr = (place.yb - place.ya) / 2 + arm, mid = (xl + xr) / 2;
    const float al = place.nx - MarkNameGap(c.p) - mid, ar = std::max(place.rx, place.mx1) + MarkNameGap(c.p) - mid;
    auto paint = [&](int part, const Pose& at, auto&& draw) {
        Lists* out = c.Own(Hash().I(0x4C46).I(part).I(i).F(xl).F(xr).F(ya).F(yb).F(hr).F(al).F(ar).F(u).I(static_cast<int64_t>(c.lookKey)).h, 1, at);
        if (!out)
            return;
        Painter q = c.p.With(*out);
        q.Into({c.e.x0, c.e.y0, c.e.x1, c.e.y1});
        auto box = [&](float x0, float y0, float x1, float y1) { q.Fill({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, kFamFrame, 0, 1, out->v[kLLight]); };
        auto ring = [&] {
            for (const float y : {-hr, hr - arm})
                box(-w, y, al, y + arm), box(ar, y, w, y + arm);
            box(-w, arm - hr, 2 * u - w, hr - arm), box(w - 2 * u, arm - hr, w, hr - arm);
        };
        draw(q, box, ring);
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    };
    paint(0, Pose::Turn({xl + w, ya + h2}, {1, 0}, 1 + kick / w, 1), [&](Painter& q, auto&& box, auto&& ring) {
        {
            const LitAs body(q, id, kLightGlass);
            box(-w, -h2, w, h2);
        }
        const LitAs edge(q, id, kLightLine);
        ring(), box(2 * u - w, arm - hr, 5 * u - w, hr - arm);
    });
    c.Own(1); // (its name's and its icon's slot, kept empty: they keep their own colours, OW 2179)
    if (!(burst < 1))
    {
        c.Own(1);
        return;
    }
    // (grown past the row's ends alone, so its lines never cross the name over or under it)
    const float far = kRowKickU * u * out3(burst);
    paint(1, Pose::Turn({xl + w, ya + h2}, {1, 0}, 1 + far / w, 1), [&](Painter& q, auto&&, auto&& ring) {
        const LitAs out(q, id, kLightOwn);
        ring();
    });
}
// WHO FIRES AT US, WHO HITS (the maintainer, 19 Dec, OW 2273: the shots along the row, "but make the hit bursts at the row's end
// more noticeable (outwards, preferably, so the inside of the panel remains readable)"; before it the row's own light in two
// tiers, OW 2169). Each round of its that is aimed at us (Contact::shotAge, the game's own rounds in flight: threat_rules.h
// ShotsPass) runs along its row from its icon to the panel's edge as it is seen, behind the words and dimmed there; while its
// hits on us are held (Hitting: the game's hit reports' owner) a burst stands outside the panel's edge at the row, and each hit
// flares it. The side is the one with the screen's room: the list stands at the left, so the right. Told from a miss by its shape
// and its place, never by colour alone. Calm motion, or a ship that fires whose rounds' times are not read (Contact::firing
// alone): the same shapes standing still. Painted once each, moved and dimmed by their slots (no vertex sent again, no draw more)
void RowShot(Ctx& c, const Contact& r, const HitHold& h, int i, const RowPlace& at, float x0, float x1, float rangeL)
{
    constexpr int kShots = HitHold::Call::kShots;
    const int fire = Fire(r, h, c.m.given.t);
    if (!fire || i >= kListMost)
    {
        for (int k = 0; k < kShots + 2; ++k)
            c.Own(1);
        return;
    }
    const float u = c.u, dir = x0 + x1 < c.W ? 1.0f : -1.0f; // (its half of the screen, as the placing asks it)
    const HitHold::Call* call = r.id.Has() ? h.CallOf(r.id.v) : nullptr;
    const bool moves = c.e.life->moves && call && call->shots > 0;
    const float thick = std::max(2.0f, roundf(kShotThick * u)), from = dir > 0 ? h.iconX[i] + h.iconS[i] / 2 + 2 * u : x1, to = dir > 0 ? x1 : h.iconX[i] - h.iconS[i] / 2, way = fabsf(to - from);
    auto slot = [&](int part, float light, const Pose& pose, auto&& draw) {
        Lists* out = c.Own(Hash().I(0x5348).I(part).I(i).F(u).F(thick).I(static_cast<int64_t>(c.lookKey)).h, light, pose);
        if (!out)
            return;
        Painter q = c.p.With(*out);
        q.Into({c.e.x0, c.e.y0, c.e.x1, c.e.y1});
        draw(q, out->v[kLLight]);
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    };
    auto box = [](Painter& q, std::vector<V>& into, float l, float t, float rt, float b, float white, float a) { q.Fill({{l, t}, {rt, t}, {rt, b}, {l, b}}, kFamHostile, white, a, into); };
    // (a round, its head at 0, 0 pointing along x: a white-hot head, a glow, a tail thinning out behind)
    auto tracer = [&](Painter& q, std::vector<V>& into) {
        const float tail = kShotLong * u;
        for (int k = 0; k < 4; ++k)
            box(q, into, -tail * (k + 1) / 4, -thick / 2, -tail * k / 4, thick / 2, 0.15f, 0.85f * (1 - k / 4.0f));
        box(q, into, -tail * 0.5f, -thick * 1.5f, 0, thick * 1.5f, 0, 0.22f), box(q, into, -14 * u, -thick / 2, 0, thick / 2, 1.0f, 1.0f);
    };
    // (a round's light with its head `d` along its way: dim while it stands behind the name or the range, out at the edge)
    auto lightAt = [&](float d) {
        const float head = from + dir * d, back = head - dir * kShotLong * 0.6f * u, l = std::min(head, back), rt = std::max(head, back);
        const bool name = rt > at.nx - 2 * u && l < h.nameEnd[i] + 2 * u, range = rt > rangeL - 2 * u && l < at.rx + 2 * u;
        return (name ? kShotBehindName : range ? kShotBehind : 1.0f) * std::min(1.0f, std::max(0.0f, (way + 6 * u - d) / (6 * u)));
    };
    const float lanes[kShots] = {-0.26f, 0.0f, 0.26f}, lane = at.yb - at.ya - (at.lines > 1 ? at.inkB - at.yc : 0.0f);
    const float out = kBurstOut * c.p.Base().s, edge = dir > 0 ? x1 : x0;
    float past = moves ? 0.0f : 1.0f; // (a round that has just gone out over the edge)
    const float gap0 = dir > 0 ? h.nameEnd[i] + 2 * u : at.rx + 2 * u, gap1 = dir > 0 ? rangeL - 2 * u : x1;
    for (int k = 0; k < kShots; ++k)
    {
        const float age = moves ? static_cast<float>(c.m.given.t - call->shot[k]) : 0.0f;
        if (moves && age >= kShotFlight * 0.9f)
            past = std::max(past, 1 - (age - kShotFlight * 0.9f) / 0.25f);
        if (moves ? !(age >= 0 && age < kShotFlight) : k > 0 || gap1 - gap0 < kShotLong * u) // (still: one, where no word stands)
            c.Own(1);
        else
            slot(1, moves ? lightAt(way * age / kShotFlight) : 1.0f,
                 Pose::Turn({moves ? from + dir * way * age / kShotFlight : (gap0 + gap1 + dir * kShotLong * u) / 2, at.yc + (moves ? lanes[k] * std::min(lane, at.inkB - at.ya) : 0.0f)}, {dir, 0}), tracer);
    }
    if (fire != 2) // (who fires and misses: a round gone past, outside the panel's edge - steady between two rounds)
    {
        slot(0, kPastHeld + (1 - kPastHeld) * past, Pose::Turn({edge, at.yc}, {dir, 0}), [&](Painter& q, std::vector<V>& into) {
            for (int k = 0; k < 4; ++k)
                box(q, into, out * k / 5, -thick / 2, out * (k + 1) / 5, thick / 2, 0.35f, 0.25f + 0.2f * k);
            box(q, into, out * 0.8f, -thick / 2, out, thick / 2, 1.0f, 1.0f);
        });
        c.Own(1);
        return;
    }
    c.Own(1);
    // (the burst: a half star outside the panel's edge, its middle white, the edge lit white over the row)
    const double since = call ? c.m.given.t - call->hitAt : 1e9;
    const float flare = c.e.life->moves && since >= 0 && since < kBurstFlare ? (1 - static_cast<float>(since) / kBurstFlare) * c.e.life->fx : 0.0f, grow = 0.82f + 0.18f * flare;
    slot(2, kBurstHeld + (1 - kBurstHeld) * flare, Pose::Turn({edge, at.yc}, {dir, 0}, grow, grow), [&](Painter& q, std::vector<V>& into) {
        const float half = kBurstHalf * u;
        auto fan = [&](float rx, float ry, float white, float a) {
            std::vector<P> f;
            for (int k = 0; k <= 10; ++k)
                f.push_back({rx * sinf(3.1415927f * k / 10), -ry * cosf(3.1415927f * k / 10)});
            q.Fill(f, kFamHostile, white, a, into);
        };
        fan(out * 0.8f, half * 0.85f, 0.0f, 0.6f), fan(out * 0.42f, half * 0.55f, 1.0f, 1.0f);
        for (int k = 0; k < 7; ++k) // (its rays, every other one long, the middle one the longest)
        {
            const float an = 3.1415927f * (k / 6.0f - 0.5f), l = k % 2 ? 1.0f : 0.75f;
            q.SoftLine({{0, 0}, {out * l * cosf(an), half * l * sinf(an)}}, 0, std::max(1.5f, 3.2f * u), kFamHostile, 0.7f, 1.0f, into);
        }
        box(q, into, -2 * u, -half * 0.85f, 2 * u, half * 0.85f, 1.0f, 1.0f);
    });
}
} // namespace

void PaintList(Ctx& c)
{
    Painter& p = c.p;
    const Model& m = c.m;
    // (the threat scope in its upper part, ScopeOver: the one frame from `top`, its own rows from under the scope)
    const float u = c.u, x0 = c.e.x0 + p.Reach(0), top = c.e.y0 + p.Reach(1), x1 = c.e.x1 - p.Reach(2), y1 = c.e.y1 - p.Reach(3);
    const float scope = c.e.bare ? 0.0f : ScopeOver(m, c.e, c.in, p);
    int idx[16];
    int all = 0;
    const int n = ListRowsAt(m, c.e, idx, all);
    // the rows (ListLayout) from the outline's top, the content's ends `in` inside its sides; the range's column 15 u in from
    // the right end (the held row's right bracket outside it), a name's end icon-word left of it (PlaceOf)
    const Gaps gs = PanelGaps(p, u);
    const float in = gs.inset, gap = gs.row;
    // (the tabs' names sized for the width MeasureList sized them for)
    const TabsAsk ask{WidthKept(c.e), TabsKept(c.e), c.in};
    const RowsPlan plan = PlanKept(c.e);
    // (under the scope the list stands at the panel's foot, as high as it is, the allies' rows with it: MeasureList's cap height is the
    // scope's alone)
    const ListRows laid = ListLayout(p, u, n, all - n, c.e.bare, TabsOn(m) ? &ask : nullptr, &plan);
    const float y0 = scope > 0 ? std::max(top + scope, y1 - laid.H) : top;
    ListAt a{u, x0, y0, x1, y1, in, x0 + in, x1 - in, laid, {}, idx, n, all};
    const ListRows& lay = a.lay;
    const HitHold& kept = Holds(c.e);
    if (c.chrome && !lay.bare) // (bare, the sensor-range cue's B: its row alone, no panel)
    {
        // (what the panels' glide holds with the top edge, h2_grow.h Framed::head: the header, so a row that comes or goes moves it
        // and the scope over it; while the scope's room opens or closes, nothing - the whole list stays with its foot, still)
        const bool scopeMoves = m.given.t >= kept.scopeAt && m.given.t - kept.scopeAt < kScopeMoveS;
        p.HousePanel(x0, top, x1, y1), p.Out().frames.back().head = scopeMoves ? 1.0f : y0 - top + lay.RowTop(0, u);
        // (each ship's row is named, so each glides to its new place by the panels' one motion, h2_grow.h RowsGo: with the foot, coming out
        // from under the header; under the scope, where the frame keeps its size when a ship joins or leaves, the header is a row too)
        if (!scopeMoves)
        {
            if (scope > 0)
                c.e.kept.rows.push_back({0x115700, y0});
            for (int i = 0; i < all; ++i)
            {
                if (i == n && lay.Foot()) // (the allies' heading from its line on: at the foot it stands still, whatever the last ship's row does)
                    c.e.kept.rows.push_back({0x115702, y0 + lay.FootTop(u) - (n > 0 ? lay.g.iconWord + u : 0.0f)});
                if (const Contact& r = RowOf(m, c.e, idx, n, i); r.id.Has())
                    c.e.kept.rows.push_back({Hash().I(0x115701).I(r.id.v).h, y0 + lay.RowTop(i, u)});
            }
            if (lay.Foot() && all == n) // (that heading alone)
                c.e.kept.rows.push_back({0x115702, y0 + lay.FootTop(u) - (n > 0 ? lay.g.iconWord + u : 0.0f)});
        }
        // (THE NAMES' ROOM, said: what its content asks, the cap not counted, the width it holds, a name's room on its rows - the
        // least and the most of them, one number when every row's is the same: RowEnds - base px)
        a.outline = p.Outline(x0, y0, x1, y1);
        if (lay.Foot())
            AlliesHead(p, m, a);
        float least = 1e9f, most = 0, column = 1e9f;
        for (int i = 0; i < n; ++i)
        {
            float range = 0, meter = 0;
            RowEnds(p, a, i, range, meter);
            const float end = range - (NameEndIn(lay, u) - RangeEnd(lay, u)), room = (end - (a.cx0 + lay.nameX)) / p.Base().s;
            least = std::min(least, room), most = std::max(most, room), column = std::min(column, end);
        }
        // (ITS WIDTH GLIDES WITH THE SCOPE'S ROOM, OW 2530: what stands right of the names' room - the ranges, the marks at a row's
        // end - goes with the right edge, the names with the left, so no word is cut nor left behind: h2_grow.h)
        // (over the first row, its header: just past its title's end - the count right of it whole with its lines, their glow and
        // the words' dark bed, which reach far past the word, nearly to the title: ListWords; seen on the bench film, 21 Dec)
        const std::wstring hw = CountWord(m);
        const float count = !hw.empty() ? a.cx1 - WidthAs(p, kRoleStatus, hw, kListTitle * u) - 2 * Painter::kStatusOver * u : column;
        const float head = kept.titleEnd > 0 && kept.titleEnd < count ? kept.titleEnd + 2 * u : count;
        if (n > 0 && column > a.cx0 + lay.nameX)
        {
            Framed& f = p.Out().frames.back();
            f.column = column, f.headColumn = std::max(a.cx0 + lay.nameX, std::min(column, head)), f.headY = y0 + lay.RowTop(0, u);
        }
        c.e.drew.push_back("the list's hard cap: " + std::to_string(plan.most) + " one-line rows, " + std::to_string(all - n) + " of " + std::to_string(m.allies.size()) + " allies in them; " + std::to_string(n) + " contacts' rows");
        char said[200], rooms[48];
        if (n > 0 && most - least > 0.05f)
            snprintf(rooms, sizeof rooms, "%.1f to %.1f", least, most);
        else
            snprintf(rooms, sizeof rooms, "%.1f", n > 0 ? least : (a.cx1 - a.cx0 - lay.nameX - NameEndIn(lay, u)) / p.Base().s);
        snprintf(said, sizeof said, "the list's width: its content asks %.1f base px, it stands at %.1f (its row's cap %.0f); a name's room %s",
                 kept.asked / p.Base().s, kept.width / p.Base().s, c.e.row ? c.e.row->cap : 0.0f, rooms);
        c.e.drew.push_back(said);
    }
    if (lay.tabH > 0) // (the filter tabs' boxes, in ListFilter's order - the host's slots follow it: hud2.cpp kCoreSlots; each its
                      // cell and half the room to the next, the row's height and half the gaps over and under it)
    {
        const std::vector<P> outline = p.Outline(x0, y0, x1, y1);
        const float ya = y0 + lay.TabsTop(u), yb = ya + lay.tabH;
        const TabCells t = ListTabs(p, lay, p.KeepIn(outline, a.cx0, ya, yb, in, 1), p.KeepIn(outline, a.cx1, ya, yb, in, -1), u);
        // (each box its icon's cell, and where two meet the line between them halfway across the gap - one box a tab, the host's
        // five spots: hud2.cpp kCoreSlots; one name shows at a time, so no name widens a box. The boxes kept: the tab under the
        // pointer, whose name shows, is read against them - TabHovered, one geometry for the click and the hover)
        HitHold& boxes = Holds(c.e);
        for (int k = 0; k < kFilters; ++k)
        {
            const float lo = t.x[k], hi = t.x[k] + t.w[k];
            const float l = k > 0 ? (t.x[k - 1] + t.w[k - 1] + lo) / 2 : lo - t.gap / 2, r = k + 1 < kFilters ? (hi + t.x[k + 1]) / 2 : hi + t.gap / 2;
            c.e.hits.push_back({l, ya - gap / 2, r, yb + gap / 2, ActionKind::Filter, static_cast<uint32_t>(k)});
            boxes.tabX0[k] = l, boxes.tabX1[k] = r;
        }
        boxes.tabY0 = ya - gap / 2, boxes.tabY1 = yb + gap / 2;
        if (c.chrome) // (their names' size said: TabNamePx)
        {
            char said[320];
            const float xl = p.KeepIn(outline, a.cx0, ya, yb, in, 1), xr = p.KeepIn(outline, a.cx1, ya, yb, in, -1);
            snprintf(said, sizeof said, "the filter tabs' names at %.1f px, their capitals %.1f px high%s; the row %.1f px in the %.1f between the content's ends (%.1f from its left, %.1f from its right)",
                     lay.tabPx, lay.tab.H(),
                     !lay.tabFits ? ", at their role's smallest and still too wide: the icons closer"
                     : lay.tabUnder ? ", under the floors where the five fit (list.tabs.small: their role's own smallest)" : "",
                     t.need, xr - xl, xl - a.cx0, a.cx1 - xr);
            c.e.drew.push_back(said);
        }
    }
    Ctx cw = c.Words(); // (its words where they were always drawn: the header after the panel, each row's before its range)
    if (c.w)
    {
        a.outline = p.Outline(x0, y0, x1, y1);
        if (!lay.bare)
            ListWords(cw, a, -1);
    }
    const bool clicks = ListClicks(m);
    if (!clicks)
        c.e.hits.clear();
    for (int i = 0; i < all; ++i)
    {
        if (c.w)
            ListWords(cw, a, i);
        const Contact& r = RowOf(m, c.e, idx, n, i);
        const bool held = m.target.id.Has() && r.id.Has() && r.id.v == m.target.id.v;
        RoleAs vo(p, held ? kRoleListHeld : kRoleListRow);
        const RowPlace at = PlaceOf(p, a, kept, i, held);
        const float ya = at.ya, yb = at.yb, lineTop = at.lineTop, rx = at.rx;
        NameGoes(c, a, kept, r, i, held, at);
        // (its light: a hit's flash, a newcomer's: RowFlash; who fires at us and who hits: RowShot)
        RowFlash(c, r, kept, i, at, a.cx0 - 3 * u, ya - 3 * u, a.cx1 + 3 * u, yb + 3 * u, std::max(1.0f, lay.rowGap / 2));
        RowShot(c, r, kept, i, at, lay.bare ? a.cx0 : x0, lay.bare ? a.cx1 : x1, rx - RangeCol(lay, u));
        RowMeters(c, lay, at, r, i, idx[i]);
        if (r.id.Has() && clicks) // (the row and half the gaps either side: the rows' boxes meet)
        {
            HitBox hb;
            hb.x0 = x0, hb.y0 = ya - lay.rowGap / 2, hb.x1 = x1, hb.y1 = yb + lay.rowGap / 2, hb.kind = ActionKind::Target, hb.subject = r.id.v;
            c.e.hits.push_back(hb);
        }
        if (i >= n) // (an ally's: his name has the range's place - ListWords -, and he has a range as the target alone)
            continue;
        if (r.range.Has())
            c.Live(rx, lineTop, Dist(r.range.v), kListRow * u, "ra", held ? 1.0f : 0.86f);
        else if (r.range.IsUnknown())
            c.Live(rx, lineTop, L"", kListRow * u, "ra", 0.86f); // (no word, its slot kept)
    }
}
} // namespace h2
