// HUD 2's weapons box (h2_kinds.h's weapons kind): a row a gun and a launcher. What the panels share: h2_panels_kit.h.
#include "h2_panels_kit.h"
#include "h2_buttons.h"
#include "h2_groupedit.h"
#include "h2_text.h" // (Utf8)
#include "h2_lb.h" // the LB layer's faces in the weapons box's key column (unit 11)

#include <algorithm>
#include <optional>
#include <climits>
#include <cmath>
#include <cstdio>

namespace h2
{
using namespace panelkit;

// ---- the weapons box: a row for each gun and each launcher the ship carries (the maintainer, 6 Dec 03:07: "Each
// weapon/launcher gets its own row") - the guns first, in their groups' order (a gun in no group after them), each with the
// fire key's chip where the fire key fires it (its group the active one, or no groups in play), its group's mark (the active
// group's the filled yellow chip, another group's its outline) and its name; then the launchers - missiles, torpedoes, cruise
// disruptors, mines, counter-measures - each with its key's chip (the launch key; the torpedo row's key, the game's torpedo
// or cruise disruptor action; the mine and counter-measure slots' keys), its munition (not given: its kind's word) and its
// rounds at the right end. A column for each part, every row on one pitch (its tallest part's: a table), the group's chip at
// the key chip's size. The mine and counter-measure droppers stay the D-pad sub-panel's with their counts (the maintainer, 6
// Dec 03:46: "they should stay"): one of a kind is the pad's only, two or more of a kind each a row here too (his word, 6
// Dec). No gun is ever left out (9 Dec 04:47: "I'm not sure I like the idea of hiding gun rows") and none shares a row (17
// Dec 19:43: "One row per gun"): too many for the room, the box takes the next smaller text (h2_frame.cpp Place).
namespace
{
constexpr float kWeapRow = 24, kWeapAmmo = 26;
constexpr int kNameMost = 2; // (a name's lines at most: kNameLines, h2_panels_kit.h)
constexpr const wchar_t* kNoWeapons = L"No weapons"; // (the box of a ship without one, while its weapon groups are edited)
enum WrSrc : int
{
    kWrSrcGun,
    kWrSrcLauncher,
    kWrSrcGone // (a count's alone: a lost launcher's, its place in Weapons::gone)
};
struct WRow
{
    int src = kWrSrcGun, at = -1; // its gun's or its launcher's index
    int gone = -1;                // a lost weapon's off the ship: its place in Weapons::gone
    std::wstring name;            // its words
    int group = -1;               // its group's number (-1: no mark)
    bool held = false;            // its group the active one
    const Binding* key = nullptr; // its key's binding (none: no chip)
    bool count = false;           // a count at its right end (a launcher's rounds)
    bool many = false;            // ... of more than two figures (HasMany)
    float tier = 1;
    int whole = 0;                // 0 whole (or not read), 1 damaged, 2 destroyed (WholeOf)
    std::vector<uint32_t> ids;    // the weapon on it (WeaponId; a list: h2_damage.h Last's)
};
inline bool HasMany(const Fact<int>& rounds) { return rounds.Has() && rounds.v > 99; }
// a weapon's state: 0 whole (its health not read counts as whole), 1 damaged (under kDamageWhole), 2 destroyed (0)
int WholeOf(const Fact<float>& health)
{
    if (!health.Has())
        return 0;
    return health.v <= 0 ? 2 : health.v < kDamageWhole ? 1 : 0;
}
int GunWhole(const Gun& g) { return WholeOf(g.health); }
// a damaged one's health in per cent, 1 at least (the live key)
int HealthPct(const Fact<float>& health) { return static_cast<int>(std::max(1L, lroundf(health.v * 100))); }
// a gun switched off by the player: the fire key fires its group (or no groups are in play) and it is off; another group's
// guns are off too - they are not its group's, no such row; not read: on
bool GunOff(const Weapons& w, const Gun& g)
{
    if (!g.on.Has() || g.on.v || GunWhole(g) == 2)
        return false;
    return w.active.IsNone() || (w.active.Has() && g.group.Has() && g.group.v == w.active.v);
}
constexpr float kOffTier = 0.6f; //(a switched-off gun's words [P]: dimmer than a launcher's)
// (a row's state: damaged its health a meter under its name, OW 1810, h2_damage.h DamageGauge; destroyed no word, its name red
// and crossed out, OW 11 Dec 00:36)
// each weapon's life a frame on (the lost ones': health 0)
void StepDamage(const Model& m, LiveEnds& ends, const DamageLook* k)
{
    ends.damageLook = k;
    if (!k)
        return;
    const Weapons& w = m.weapons;
    const double t = m.given.t;
    auto step = [&](const Fact<int>& sub, bool launcher, int at, const Fact<float>& health) {
        ends.damage.Step(*k, WeaponId(sub, launcher, at), health.Has() ? health.v : 1.0f, t);
    };
    for (size_t i = 0; i < w.guns.size(); ++i)
        step(w.guns[i].sub, false, static_cast<int>(i), w.guns[i].health);
    for (size_t i = 0; i < w.launchers.size(); ++i)
        step(w.launchers[i].sub, true, static_cast<int>(i), w.launchers[i].health);
    for (const LostWeapon& x : w.gone)
        ends.damage.Step(*k, WeaponId(x.sub, x.launcher.Has() && x.launcher.v, x.at.Has() ? x.at.v : 0), 0, t);
}
constexpr int kWrMost = LiveEnds::kCounts; // (rows at most; more are not drawn - no ship mounts that many)
const wchar_t* const kLaunchWord[] = {L"Missile", L"Torpedo", L"Mine", L"Countermeasure", L"Cruise Disruptor"};
// the launchers' order down the box, by LauncherKind (missile, torpedo, mine, counter-measure, disruptor): its place
constexpr int kLaunchRank[] = {0, 1, 3, 4, 2};
constexpr int kLaunchKinds = static_cast<int>(sizeof kLaunchRank / sizeof kLaunchRank[0]);
static_assert(kLaunchKinds == kLaunchDisruptor + 1 && sizeof kLaunchWord / sizeof kLaunchWord[0] == kLaunchKinds, "LauncherKind's rows");
// a launcher kind's key (h2_model.h Input; none: no chip)
const Binding* LaunchKey(const Input& in, int kind)
{
    switch (kind)
    {
    case kLaunchMissile: return &in.launch;
    case kLaunchTorpedo:
    case kLaunchDisruptor: return &in.torpedo;
    case kLaunchMine: return &in.slots[3];
    case kLaunchCm: return &in.slots[2];
    default: return nullptr;
    }
}
// a binding's glyph path in the report (the model's own names)
const char* KeyPath(const Input& in, const Binding* b, char* buf, size_t n)
{
    if (b == &in.fire)
        return "input.fire.glyph";
    if (b == &in.launch)
        return "input.launch.glyph";
    if (b == &in.torpedo)
        return "input.torpedo.glyph";
    for (int i = 0; i < 4; ++i)
        if (b == &in.slots[i])
            return snprintf(buf, n, "input.slots[%d].glyph", i), buf;
    return "input";
}
// the box's rows, a weapon a row, always (the maintainer, 17 Dec 19:43: "One row per gun"), into `out`, at most kWrMost
// (`c`: a gun or launcher whose words are not read named in its report; a gun whose name is not read is a row by its kind's
// word, "Gun", as a launcher's by its kind's - the fire key's chip shows on it - a launcher whose kind is not read either has
// no row)
void RowsOf(const Model& m, std::vector<WRow>& out, Ctx* c)
{
    out.clear();
    const Weapons& w = m.weapons;
    char path[64];
    const bool noGroups = w.active.IsNone(); // (no groups in play: the fire key fires every gun)
    // the guns in their groups' order, each group's in the order mounted (a gun in no group, or its group not read, after);
    // a destroyed one (Weapons::gone: off the ship) in the place it had
    struct Mount
    {
        const Gun* g;
        const LostWeapon* lost;
        int at; // the gun's index, -1 a lost one's
        int group;
    };
    auto groupNo = [](const Fact<int>& g) { return g.Has() && g.v > 0 ? g.v : -1; };
    std::vector<Mount> order;
    order.reserve(w.guns.size() + w.gone.size());
    for (size_t i = 0; i < w.guns.size(); ++i)
        order.push_back({&w.guns[i], nullptr, static_cast<int>(i), groupNo(w.guns[i].group)});
    for (const LostWeapon& x : w.gone) // (their order: each place counts the lost ones before it)
        if (x.launcher.Has() && !x.launcher.v && x.at.Has())
            order.insert(order.begin() + std::min<size_t>(order.size(), static_cast<size_t>(std::max(0, x.at.v))), {nullptr, &x, -1, groupNo(x.group)});
    std::stable_sort(order.begin(), order.end(), [&](const Mount& a, const Mount& b) {
        return (a.group < 0 ? INT_MAX : a.group) < (b.group < 0 ? INT_MAX : b.group);
    });
    for (const Mount& mt : order)
    {
        const int i = mt.at;
        if (c && mt.g && mt.g->group.IsUnknown())
            snprintf(path, sizeof path, "weapons.guns[%d].group", i), c->Unknown(path);
        const Fact<std::wstring>& nf = mt.g ? mt.g->name : mt.lost->name;
        const bool named = nf.Has() && !nf.v.empty();
        if (!named && c && mt.g && nf.IsUnknown())
            snprintf(path, sizeof path, "weapons.guns[%d].name", i), c->Unknown(path);
        const std::wstring name = named ? nf.v : std::wstring(L"Gun");
        const int grp = mt.group, whole = mt.g ? GunWhole(*mt.g) : 2;
        const bool off = mt.g && GunOff(w, *mt.g);
        const uint32_t id = mt.g ? WeaponId(mt.g->sub, false, i) : WeaponId(mt.lost->sub, false, mt.lost->at.Has() ? mt.lost->at.v : 0);
        if (static_cast<int>(out.size()) >= kWrMost)
            break;
        WRow r;
        r.src = kWrSrcGun, r.at = i, r.name = name, r.group = grp, r.whole = whole, r.ids = {id};
        r.gone = mt.lost ? static_cast<int>(mt.lost - w.gone.data()) : -1;
        r.held = grp >= 0 && w.active.Has() && w.active.v == grp;
        r.key = noGroups || r.held ? &m.input.fire : nullptr;
        if (off) // (switched off: the fire key does not fire it - no key on its row, its words dimmed)
            r.key = nullptr, r.tier = std::min(r.tier, kOffTier);
        out.push_back(r);
    }
    if (c && w.active.IsUnknown())
        c->Unknown("weapons.active");
    // the launchers, by kind (a kind not read after them)
    struct LMount
    {
        const Launcher* l;
        const LostWeapon* lost;
        int at; // the launcher's index, -1 a lost one's
        int kind;
    };
    auto kindNo = [](const Fact<int>& k) { return k.Has() && k.v >= 0 && k.v < kLaunchKinds ? k.v : -1; };
    std::vector<LMount> lorder;
    lorder.reserve(w.launchers.size() + w.gone.size());
    for (size_t i = 0; i < w.launchers.size(); ++i)
        lorder.push_back({&w.launchers[i], nullptr, static_cast<int>(i), kindNo(w.launchers[i].kind)});
    for (const LostWeapon& x : w.gone)
        if (x.launcher.Has() && x.launcher.v && x.at.Has())
            lorder.insert(lorder.begin() + std::min<size_t>(lorder.size(), static_cast<size_t>(std::max(0, x.at.v))), {nullptr, &x, -1, kindNo(x.kind)});
    std::stable_sort(lorder.begin(), lorder.end(), [&](const LMount& a, const LMount& b) {
        return (a.kind < 0 ? kLaunchKinds : kLaunchRank[a.kind]) < (b.kind < 0 ? kLaunchKinds : kLaunchRank[b.kind]);
    });
    int droppers[2] = {}; // (the mine droppers mounted, the counter-measure droppers; a lost one counted: its kind's rows stay)
    for (const LMount& mt : lorder)
        if (mt.kind == kLaunchMine || mt.kind == kLaunchCm)
            ++droppers[mt.kind == kLaunchMine ? 0 : 1];
    static const Launcher kNoLauncher; // (a lost one's: nothing read)
    for (const LMount& mt : lorder)
    {
        const Launcher& L = mt.l ? *mt.l : kNoLauncher;
        const Fact<std::wstring>& words = mt.l ? L.munition : mt.lost->name;
        const int i = mt.at, kind = mt.kind;
        // (one mine dropper, one counter-measure dropper: the D-pad sub-panel's alone, with its count; two or more of a
        // kind: every one of that kind a row here too - the maintainer, 6 Dec)
        if ((kind == kLaunchMine || kind == kLaunchCm) && droppers[kind == kLaunchMine ? 0 : 1] < 2)
            continue;
        WRow r;
        r.src = kWrSrcLauncher, r.at = i, r.tier = 0.85f;
        r.ids = {mt.l ? WeaponId(L.sub, true, i) : WeaponId(mt.lost->sub, true, mt.lost->at.v)};
        r.key = kind >= 0 ? LaunchKey(m.input, kind) : nullptr, r.whole = mt.l ? WholeOf(L.health) : 2;
        if (mt.lost)
            r.gone = static_cast<int>(mt.lost - w.gone.data());
        r.count = mt.l ? L.rounds.Has() || L.rounds.IsUnknown() : mt.lost->rounds.Has(); // (a lost one's rounds are still aboard)
        r.many = HasMany(mt.l ? L.rounds : mt.lost->rounds);
        if (words.Has() && !words.v.empty())
            r.name = words.v;
        else
        {
            if (c && mt.l && words.IsUnknown())
                snprintf(path, sizeof path, "weapons.launchers[%d].munition", i), c->Unknown(path);
            if (kind >= 0)
                r.name = kLaunchWord[kind];
        }
        if (r.name.empty())
        {
            if (c && mt.l && L.kind.IsUnknown())
                snprintf(path, sizeof path, "weapons.launchers[%d].kind", i), c->Unknown(path);
            continue;
        }
        if (static_cast<int>(out.size()) >= kWrMost)
            break;
        out.push_back(r);
    }
}
// the rows: each as tall as the tallest part (a key chip with its light, the name's capital, the count's), or its name's lines where it takes more than
// one, `more` each. All of a row stands on its middle: two small lines take little more than a sign's height
struct RowsLay
{
    Cap gun, ammo;
    float chipH = 0, rowH = 0, H = 0;
    float inset = 0, gap = 0; // (HUDSPACE: the gap system's inset; between two rows' chips' frames 2 px at the floor)
    float off = 0;            // (more room over the first row and under the last: off the house's cut corners, FitAt)
    float more = 0, gunPx = 0; // (the names' type size, px)
    int lines[kWrMost] = {}; // (each row's name's lines past its first)
    float h[kWrMost] = {};   // (each row's height: rowH, or its name's lines where they are higher - they stand round its middle)
    float under[kWrMost] = {}; // (of it, the room under all else of the row: the word HOLD under its sign, RowCols::hold)
    float px[kWrMost] = {};  // (each row's name's type size: gunPx, a very long one's a little under it - RowsLines)
    float Top(size_t i, float) const
    {
        float y = inset + off;
        for (size_t k = 0; k < i && k < static_cast<size_t>(kWrMost); ++k)
            y += h[k] + gap;
        return y;
    }
    float Mid(size_t i, float u) const { return Top(i, u) + (i < static_cast<size_t>(kWrMost) ? h[i] - under[i] : rowH) / 2; }
};
RowsLay RowsLayout(Painter& p, float u, size_t n, float off = 0)
{
    RowsLay r;
    r.gunPx = kWeapRow * u;
    r.gun = CapOf(p, kRoleGunRow, r.gunPx), r.ammo = CapOf(p, kRoleAmmo, kWeapAmmo * u);
    r.chipH = p.SignH();
    // (HUDSPACE, design section 2 item 3: the row is the chip alone - its light is no room - and two chips' frames stand 2 px
    // apart at the floor screen, a share of the height above it)
    const Gaps g = PanelGaps(p, u);
    r.inset = g.inset, r.off = off, r.gap = p.Base().Round(std::max(2 * p.Scene().leastK, 0.13f * g.C)); // (the base's whole px x s)
    r.rowH = std::max({r.chipH, r.gun.H(), r.ammo.H()}), r.more = LineStep(p, kRoleGunRow, r.gunPx);
    std::fill(std::begin(r.h), std::end(r.h), r.rowH);
    const float k = static_cast<float>(std::max<size_t>(n, 1));
    r.H = 2 * (r.inset + off) + k * r.rowH + (k - 1) * r.gap;
    return r;
}
// A TURRET'S ARC at its row's end (the maintainer, 19 Dec, OW 2264 "a slightly larger chevron", OW 2272 "Looks right"): the ship
// from above in a disc, a solid chevron standing out of it at the top for the nose, where the gun can shoot filled; a gun that
// cannot shoot toward the target: the same section dim and the disc struck through. Which guns have one: those that can shoot
// abeam or aft (h2_model.h Gun::arcRight, the game's own test) - what a fixed gun never can, its muzzle cone counted - so no
// name in a ship's or an equipment file decides it. Not read: none.
// Disc and chevron together are a row's pitch less 1 px, from the row's foot up: 1 px clear of the row above at every size
bool HasArc(const Model& m, const WRow& r)
{
    if (r.src != kWrSrcGun || r.at < 0 || r.whole == 2)
        return false;
    return GunTurret(m.weapons.guns[static_cast<size_t>(r.at)]); // (h2_model.h: the one rule)
}
// whether the row's gun may have an arc in some state of it: a turret whole, damaged or destroyed; a lost gun (off the ship) that was one, or
// whose arcs were never read
bool CanArc(const Model& m, const WRow& r)
{
    if (r.src != kWrSrcGun)
        return false;
    if (r.gone >= 0)
    {
        const Fact<bool>& turret = m.weapons.gone[static_cast<size_t>(r.gone)].turret;
        return !turret.Has() || turret.v;
    }
    return r.at < 0 || r.at >= static_cast<int>(m.weapons.guns.size()) || GunTurret(m.weapons.guns[static_cast<size_t>(r.at)]);
}
struct ArcLay
{
    float whole, slit, chevron, disc, gap; // (px: disc and chevron together, the dark slit between them, the chevron under its point, the disc, the name's room off it)
    ArcLay(const RowsLay& lay, float u) : whole(floorf(lay.rowH + lay.gap) - 1), slit(std::max(1.0f, roundf(0.08f * whole))), chevron(std::max(2.0f, roundf(0.21f * whole))), disc(whole - slit - chevron), gap(6 * u) {}
    float Cost() const { return disc + gap; }
};
void PaintArc(Painter& p, const Gun& g, const ArcLay& a, float right, float foot, float u)
{
    const bool bears = !(g.bears.Has() && !g.bears.v); // (no target: nothing it cannot reach)
    const float R = a.disc / 2, top = roundf(foot) - a.whole, cx = floorf(right) - R, cy = top + a.chevron + a.slit + R, edge = std::max(1.0f, roundf(1.2f * u)), r1 = R - edge / 2;
    // (in the ink layer: no glow in the row gap, and the faint rim stays faint when the panel's light rises)
    std::vector<V>& ink = p.Out().v[kLInk];
    const auto at = [&](float r, int part) { // (the start of the part-th of 64 round the ship, from the nose by starboard)
        const float t = 6.2831853f * part / 64;
        return P{cx + r * sinf(t), cy - r * cosf(t)};
    };
    std::vector<P> rim;
    for (int k = 0; k <= 64; k += 2)
        rim.push_back(at(r1, k));
    p.SoftLine(rim, 0, edge, kFamFrame, 1.0f, 0.3f, ink);
    const auto lit = [&](int part) { return ((part < 32 ? g.arcRight.v >> part : g.arcLeft.v >> (63 - part)) & 1) != 0; };
    const float r = bears ? R : r1, light = bears ? 0.95f : 0.4f;
    int dark = 0;
    while (dark < 64 && lit(dark))
        ++dark;
    if (dark == 64) // (all round)
    {
        std::vector<P> all;
        for (int k = 0; k < 64; k += 2)
            all.push_back(at(r, k));
        p.Fill(all, kFamFrame, 1.0f, light, ink);
    }
    for (int k = 1; dark < 64 && k <= 64; ++k) // (each run of parts after a dark one a sector; convex pieces: a quarter turn at most)
    {
        if (!lit((dark + k) % 64))
            continue;
        std::vector<P> s{{cx, cy}, at(r, dark + k)};
        for (int n = 0; n < 16 && k <= 64 && lit((dark + k) % 64); ++n, ++k)
            s.push_back(at(r, dark + k + 1));
        p.Fill(s, kFamFrame, 1.0f, light, ink);
        --k; // (the next quarter of the same run begins here)
    }
    if (!bears) // (a shape, not a colour; square ends, full light)
    {
        const float s = R * 0.7071f, hw = std::max(1.2f, 2.4f * u) * 0.35355f;
        p.Fill({{cx - s - hw, cy + s - hw}, {cx + s - hw, cy - s - hw}, {cx + s + hw, cy - s + hw}, {cx - s + hw, cy + s + hw}}, kFamFrame, 1.0f, 0.95f, ink);
    }
    // (the nose: two halves, each a convex shape; its inner side follows the disc a slit off)
    const float cw = 0.75f * R, low = a.chevron + R - sqrtf(R * R - cw * cw), tip = std::max(1.0f, 0.4f * a.chevron);
    for (const float s : {-1.0f, 1.0f})
        p.Fill({{cx, top}, {cx + s * cw, top + low - tip}, {cx + s * cw, top + low}, {cx, top + a.chevron}}, kFamFrame, 1.0f, 0.95f, ink);
}
// a row's key chip on the weapons box: its button's true shape always, whatever FrameIn::buttons says (the
// maintainer, 6 Dec: "dpad buttons on the weapons panel need to be of the dpad shape, not a generic button's shape", then
// "Generalize that - the button prompt for any weapon on the weapons panel gets the true shape of that button, not the
// simplistic rectangular shape": h2_buttons.h FaceOf - the triggers', the bumpers', the D-pad's); a key, or a pad family or
// glyph not read: today's chip, its word
bool RowChip(Painter& p, const FrameIn&, const Model& m, const Binding& b, float x, float y, bool draw, float& w)
{
    ButtonFace f;
    if (!FaceOf(b, m.input.family, f))
        return false;
    w = p.Face(x, y, f, draw);
    return true;
}
// its width (none or unknown: 0)
float RowChipW(Painter& p, const FrameIn& in, const Model& m, const Binding& b)
{
    float w = 0;
    {
        VoiceAs vo(p, kBody); // (as ChipW measures a button's face)
        if (RowChip(p, in, m, b, 0, 0, false, w))
            return w;
    }
    return ChipW(p, in, m, b);
}
// the columns: the keys' (the widest chip), the groups' (the widest group chip), the names' start from the content's left,
// the counts' room ("888"); `gap` between the columns
struct RowCols
{
    float key = 0, group = 0, name = 0, count = 0, gap = 0, countGap = 0;
    float hold = 0;   // (over 0: a held key says HOLD under its sign, in so much height; 0: before it)
    float count2 = 0; // ("88": the room of a count of two figures, all the game lets a ship carry of one kind - MAX_PLAYER_AMMO, 50 -; a mod's three have theirs)
    float Count(const WRow& r) const { return r.many ? count : count2; }
};
// a key held, not tapped, that shows the hold mark (his shoulders on: h2_lb.h LbHoldMark)
bool HeldKey(const Model& m, const Binding& b) { return LbShoulders(m) && b.hold.Has() && b.hold.v; }
// a torpedo launcher's row whose key is his both-shoulders press (the LB modifier's shoulders on, a cruise disruptor
// mounted - RB held is the disruptor's then; a torpedo-only ship keeps RB held on its torpedo row: h2_lb.h LbShoulders)
bool ShoulderRow(const Model& m, const WRow& r)
{
    if (r.src != kWrSrcLauncher || r.at < 0 || r.at >= static_cast<int>(m.weapons.launchers.size()) || !LbShoulders(m))
        return false;
    const Launcher& L = m.weapons.launchers[static_cast<size_t>(r.at)];
    if (!L.kind.Has() || L.kind.v != kLaunchTorpedo)
        return false;
    for (const Launcher& o : m.weapons.launchers)
        if (o.kind.Has() && o.kind.v == kLaunchDisruptor)
            return true;
    return false;
}
// a launcher's row whose key is held, and says so: HOLD (destroyed too: the box keeps its height)
bool HoldRow(const Model& m, const WRow& r) { return r.key && r.group < 0 && !ShoulderRow(m, r) && HeldKey(m, *r.key); }
// how close the columns stand where the box has no more room: each only where the one before leaves a name more than kNameMost lines
enum Tight : int
{
    kLoose,
    kTight,  // the ring's rim in the gaps beside the number's plate, the word HOLD at its smallest
    kNoHold, // ... and no room for it: it stands under its sign (LbHoldBelow)
};
RowCols ColsOf(Painter& p, const FrameIn& in, const Model& m, const std::vector<WRow>& rows, float u, Tight tight)
{
    RowCols k;
    // (HUDSPACE: chip to digit to name the gap system's icon-word, design section 2 item 3)
    k.gap = PanelGaps(p, u).iconWord, k.countGap = 8 * u;
    for (const WRow& r : rows)
    {
        if (r.key && ShoulderRow(m, r))
            k.key = std::max(k.key, LbShoulderChip(p, m, 0, 0, false));
        else if (r.key)
            k.key = std::max(k.key, RowChipW(p, in, m, *r.key));
    }
    k.group = tight ? p.GroupW() : p.SignH(); // (one width on every ship: each row's ring, the number's plate in it)
    k.name = (k.key > 0 ? k.key + k.gap : 0) + k.group + k.gap;
    k.count = WidthAs(p, kRoleAmmo, L"888", kWeapAmmo * u), k.count2 = WidthAs(p, kRoleAmmo, L"88", kWeapAmmo * u);
    if (tight == kNoHold)
        return k.hold = LbHoldUnder(p), k;
    // (a held launcher's "HOLD [RB]" whole before its ring, the key column so much wider as it lacks)
    float lacks = 0;
    for (const WRow& r : rows)
        if (HoldRow(m, r))
            if (const float w = RowChipW(p, in, m, *r.key); w > 0)
                lacks = std::max(lacks, (tight ? LbHoldLeast(p) : LbHoldW(p)) + w - k.key);
    k.key += lacks, k.name += lacks;
    return k;
}
// the left end of the rows' columns, from the content's left end `x`: moved in off the house's cut corner the most any row needs,
// the columns one. What stands there is a key's chip, its own corners cut: by the chip's height, not the row's, and kChipOff u
// off the cut, not the whole inset - else one cut corner leaves every row room on its left that its right has not (the
// maintainer, 17 Dec 20:21: the content "centered against the panel edges")
constexpr float kChipOff = 10;
float RowsLeft(Painter& p, const std::vector<P>& outline, const RowsLay& lay, size_t n, float x, float y0, float u)
{
    float left = x;
    for (size_t i = 0; i < n; ++i)
    {
        const float mid = y0 + lay.Mid(i, u);
        left = std::max(left, p.KeepIn(outline, x, mid - lay.chipH / 2, mid + lay.chipH / 2, std::min(kChipOff * u, lay.inset), 1));
    }
    return left;
}
// the width `list` needs (px): each row's parts in their columns and its count's room, its ends moved in off the house's cut
// corners (RowsLeft; the right one each row's own), in an outline `full` wide; `least`: each name as wide as it needs
// to stand in that many lines (0: on one; NameLeast), the rows `off` px off the cut corners
// What the rows may need whatever their state: the arc of every gun that can have one (a
// turret destroyed or lost keeps its room: its row has none now, and the type must not step up as it dies, OW 2000; a lost gun's arcs
// are not kept, so it is counted as one that had), the rounds' count of every launcher (empty, or lost, its count may stand again)
// the narrowest room `s` stands in on two lines, broken at a space, or (`lines` over two) on as many as it has words
float NameLeast(Painter& p, const std::wstring& s, float px, int lines)
{
    if (lines > kNameMost)
        return WidestWord(p, kRoleGunRow, s, px);
    float least = WidthAs(p, kRoleGunRow, s, px);
    for (size_t at = s.find(L' '); at != std::wstring::npos; at = s.find(L' ', at + 1))
        least = std::min(least, std::max(WidthAs(p, kRoleGunRow, s.substr(0, at), px), WidthAs(p, kRoleGunRow, s.substr(at + 1), px)));
    return least;
}
float RowsNeed(Painter& p, const FrameIn& in, const Model& m, const std::vector<WRow>& list, float u, float full, Tight tight, int least = 0, bool cut = false, float px = 0, float off = 0)
{
    const RowsLay lay = RowsLayout(p, u, list.size(), off);
    const RowCols k = ColsOf(p, in, m, list, u, tight);
    const float in0 = lay.inset;
    const std::vector<P> outline = p.Outline(0, 0, full, lay.H);
    const float left = RowsLeft(p, outline, lay, list.size(), in0, 0, u) - in0;
    const auto rightAt = [&](size_t i) { return (full - in0) - p.KeepIn(outline, full - in0, lay.Top(i, u), lay.Top(i, u) + lay.rowH, in0, -1); };
    const float most = cut && !list.empty() ? std::max(rightAt(0), rightAt(list.size() - 1)) : 0; // (`cut`: as if every row stood at a cut corner)
    float need = 0;
    for (size_t i = 0; i < list.size(); ++i)
    {
        const float right = std::max(most, rightAt(i));
        // (its name and count, no room kept beyond: a damaged one's health is its meter under its name - the maintainer, 12
        // Dec, OW 1820 "Narrow it": the box as wide as its rows, a hit never widens it)
        const WRow& r = list[i];
        const float named = least ? NameLeast(p, r.name, lay.gunPx, least) : WidthAs(p, kRoleGunRow, r.name, px > 0 ? std::min(px, lay.gunPx) : lay.gunPx); // (`px`: the names in that size)
        const float rw = k.name + named + (r.src == kWrSrcLauncher ? 8 * u + k.Count(r) : 0) + (CanArc(m, r) ? ArcLay(lay, u).Cost() : 0);
        need = std::max(need, rw + right);
    }
    return p.Base().Ceil(need + left + 2 * in0);
}
// WHAT GIVES WAY where a ship's rows ask more than the box's room - beside the arch, and between the card in the corner over it at its tallest and what stands
// on the box (ElementOut::high) -, each only as far as it takes: its letters go smaller (OW 2811: "the font slightly reducing in size to accommodate very long names"; a name for its
// own line, all of them for the names' width in two lines or the rows' height), the box goes past its everyday width (Row::cap) as wide as a name needs to
// stay on its line and the arch leaves it, a name goes on a second line, the columns close up (Tight), and the first and the last row stand off the house's
// cut corners, the box so much higher. No letter smaller than this share of Normal's
constexpr float kLongNames = 0.8f;
float NormalOf(const ElementOut& e, float u) { return e.uN > 0 && e.uN < u ? e.uN : u; }
std::vector<std::vector<std::wstring>> RowsLines(Painter& p, const Model& m, const std::vector<WRow>& list, const RowCols& k, RowsLay& lay, float w, float u, float least);
// the box with its rows in the unit `v`: its width, how close its columns stand, how far its rows off the cut corners, and whether all of it has its room
// (`lay`: laid out so)
struct RowsFit
{
    float w = 0, off = 0;
    Tight tight = kLoose;
    bool fits = false;
};
float LeastPx(const ElementOut& e, float u) { return kLongNames * kWeapRow * NormalOf(e, u); }
// how close its columns stand and how far its rows off the cut corners, in any unit under Normal's: what the floor's letters ask, so one answer for every
// unit tried (made once for all of them)
RowsFit CloseUp(Painter& p, const FrameIn& in, const Model& m, const Row& row, const ElementOut& e, const std::vector<WRow>& list, float u)
{
    RowsFit f;
    const float full = row.w * u, room = std::min(full, BesideArch(p, in, m, row, e)), floor = kLongNames * NormalOf(e, u);
    const auto fits = [&](float off) { return RowsNeed(p, in, m, list, floor, full, f.tight, kNameMost, false, 0, off) <= room; };
    for (const Tight t : {kLoose, kTight, kNoHold})
    {
        f.tight = t, f.off = 0;
        if (fits(0))
            return f;
        int lo = 0, hi = static_cast<int>(roundf(RowsLayout(p, floor, 1).rowH)); // (whole px: lo too few, hi enough)
        if (!fits(static_cast<float>(hi)))
            continue;
        while (hi - lo > 1)
            (fits(static_cast<float>((lo + hi) / 2)) ? hi : lo) = (lo + hi) / 2;
        f.off = static_cast<float>(hi);
        return f;
    }
    f.off = 0; // (not even so - one word longer than the box: no room over the rows that serves nothing)
    return f;
}
RowsFit FitAt(Painter& p, const FrameIn& in, const Model& m, const Row& row, const ElementOut& e, const std::vector<WRow>& list, float u, float v, const RowsFit& close, RowsLay& lay)
{
    RowsFit f;
    const float full = row.w * u, room = std::min(full, BesideArch(p, in, m, row, e)), floor = kLongNames * NormalOf(e, u);
    if (v < NormalOf(e, u))
        f = close;
    const auto two = [&](float at) { return RowsNeed(p, in, m, list, at, full, f.tight, kNameMost, false, 0, f.off); };
    // (not even so: more lines, never a box wider than its room)
    const float asks = two(v), least = asks <= room || v > floor ? asks : RowsNeed(p, in, m, list, v, full, f.tight, kNameMost + 1, false, 0, f.off);
    const float lines = RowsNeed(p, in, m, list, v, full, f.tight, 0, false, LeastPx(e, u), f.off); // (each name on its line, at the floor)
    f.w = std::min(std::max(least, std::min(room, std::max(RowMost(row, p, u), lines))), RowsNeed(p, in, m, list, v, full, f.tight, 0, false, 0, f.off));
    lay = RowsLayout(p, v, list.size(), f.off);
    RowsLines(p, m, list, ColsOf(p, in, m, list, v, f.tight), lay, f.w, v, LeastPx(e, u));
    f.fits = least <= room && (!(e.high > 0) || lay.H + p.Reach(1) + p.Reach(3) <= e.high);
    return f;
}
// the unit its rows stand in: `u`, or the most under it that has its room with no name on more than two lines; the floor where none has
float RowUnit(Painter& p, const FrameIn& in, const Model& m, const Row& row, const ElementOut& e, const std::vector<WRow>& list, float u, const RowsFit& close)
{
    RowsLay lay;
    const auto fits = [&](float v) { return FitAt(p, in, m, row, e, list, u, v, close, lay).fits; };
    if (fits(u))
        return u;
    float lo = kLongNames * NormalOf(e, u), hi = u;
    for (int i = 0; i < 7; ++i)
    {
        const float mid = (lo + hi) / 2;
        (fits(mid) ? lo : hi) = mid;
    }
    return lo;
}
// where a row's name ends at most (px): before its count's room and its arc, at the content's right end `cx1` moved in off a cut
// corner; `mid` its first line's middle
float NameEnd(Painter& p, const Model& m, const std::vector<P>& outline, const RowsLay& lay, const RowCols& k, const WRow& r, float cx1, float mid, float u)
{
    float end = p.KeepIn(outline, cx1, mid - lay.rowH / 2, mid + lay.rowH / 2, lay.inset, -1);
    if (r.src == kWrSrcLauncher)
        end = p.KeepIn(outline, cx1, mid - lay.ammo.H() / 2, mid + lay.ammo.H() / 2, lay.inset, -1) + EndBearing(p, kRoleAmmo, L"0", kWeapAmmo * u) - k.Count(r) - k.countGap;
    return end - (CanArc(m, r) ? ArcLay(lay, u).Cost() : 0);
}
// its names' lines in a box `w` px wide (WordLines: past a row's room a name goes on under itself, its row that much taller),
// counted into `lay`: the measure's and the paint's one derivation. `least`: how small a name may stand to keep its one line (px)
std::vector<std::vector<std::wstring>> RowsLines(Painter& p, const Model& m, const std::vector<WRow>& list, const RowCols& k, RowsLay& lay, float w, float u, float least)
{
    w = p.Base().Px(roundf(p.Base().Of(w) * 16) / 16); // (one number from the measure and from the placed box's two ends)
    const std::vector<P> outline = p.Outline(0, 0, w, lay.H);
    const float nx = RowsLeft(p, outline, lay, list.size(), lay.inset, 0, u) + k.name;
    const RowsLay one = lay;
    std::vector<std::vector<std::wstring>> out(list.size());
    for (size_t i = 0; i < list.size(); ++i)
    {
        const float room = NameEnd(p, m, outline, one, k, list[i], w - one.inset, one.Mid(i, u), u) - nx + 0.05f * p.Base().s;
        lay.px[i] = lay.gunPx;
        for (float px = lay.gunPx; px >= least; px -= 0.5f * p.Base().s) // (the largest that fits, none: its lines at the rows' own)
            if (WidthAs(p, kRoleGunRow, list[i].name, px) <= room)
            {
                lay.px[i] = px;
                break;
            }
        out[i] = WordLines(p, {kRoleGunRow}, list[i].name, lay.px[i], room, room);
        if (out[i].size() == 2) // (broken where the two are the most even: no "II" alone under a long line)
        {
            const float even = std::min(room, NameLeast(p, list[i].name, lay.px[i], 2) + 0.05f * p.Base().s);
            if (std::vector<std::wstring> two = WordLines(p, {kRoleGunRow}, list[i].name, lay.px[i], even, even); two.size() == 2)
                out[i] = std::move(two);
        }
        lay.lines[i] = std::max(0, static_cast<int>(out[i].size()) - 1);
        if (lay.lines[i])
            lay.h[i] = std::max(lay.rowH, static_cast<float>(lay.lines[i] + 1) * lay.more), lay.H += lay.h[i] - lay.rowH;
        if (k.hold > 0 && HoldRow(m, list[i])) // (the row's middle stays: its sign, its name and its count as every row's)
            lay.under[i] = std::max(0.0f, ceilf(lay.chipH / 2 + k.hold - lay.h[i] / 2)), lay.h[i] += lay.under[i], lay.H += lay.under[i];
    }
    return out;
}
// its size: its rows (RowsOf), as wide as they need (RowsNeed) up to the most it may stand at (Row::w, Row::cap: RowMost), a
// longer name on more lines; h 0: no row to show (no weapon's words read); `drawn` the rows it shows. Kept by what it is made from
uint64_t RowsKey(const Model& m, const Row& row, const ElementOut& e, const FrameIn& in, Painter& p, float u)
{
    Hash hh, hw, hl;
    KeysWeapons(m, e, hh, hw, hl);
    hh.F(e.high).F(e.rim.cx).F(e.rim.cy).F(e.rim.r).F(row.w).F(row.cap).F(e.uN).I(m.given.W).I(m.given.H);
    return TrimKey(hh, p, u, in);
}
void RowsSize(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, float& w, float& h, int& drawn)
{
    Trim& tr = EndsOf(e).trim;
    const uint64_t key = RowsKey(m, row, e, in, p, u);
    if (tr.Find(key, w, h, &drawn))
        return;
    std::vector<WRow> list;
    RowsOf(m, list, nullptr);
    const RowsFit close = CloseUp(p, in, m, row, e, list, u);
    const float ur = RowUnit(p, in, m, row, e, list, u, close);
    RowsLay lay;
    w = FitAt(p, in, m, row, e, list, u, ur, close, lay).w;
    h = list.empty() ? 0 : lay.H;
    drawn = static_cast<int>(list.size());
    tr.Put(key, w, h, drawn, ur);
}
// the unit its rows stand in (RowUnit), kept with the size above by the same key: a paint looks it up, it does not search it again
float RowUnitKept(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u)
{
    const Trim& tr = EndsOf(e).trim;
    const uint64_t key = RowsKey(m, row, e, in, p, u);
    float w = 0, h = 0, ur = 0;
    if (tr.Find(key, w, h, nullptr, &ur) && ur > 0)
        return ur;
    int drawn = 0;
    RowsSize(m, row, e, in, p, u, w, h, drawn);
    return tr.Find(key, w, h, nullptr, &ur) && ur > 0 ? ur : u;
}
// the damaged rows live (h2_damage.h): each one as it stands this moment, then each one's health meter, whole at all times (a
// slot each row, a lost one's empty: the slots after it keep theirs)
void PaintHurt(Ctx& c, const LiveEnds& ends)
{
    const DamageLook& look = DamageOf(ends.damageLook);
    for (const LiveEnds::Hurt& h : ends.hurt)
        DamageStand(c, look, h.part, ends.damageLook ? ends.damage.Last(h.ids) : nullptr, h.picture);
    const Weapons& w = c.m.weapons;
    for (const LiveEnds::Hurt& h : ends.hurt)
    {
        const Fact<float>* health = h.at < 0 ? nullptr
                                    : h.src == kWrSrcGun && static_cast<size_t>(h.at) < w.guns.size()             ? &w.guns[static_cast<size_t>(h.at)].health
                                    : h.src == kWrSrcLauncher && static_cast<size_t>(h.at) < w.launchers.size() ? &w.launchers[static_cast<size_t>(h.at)].health
                                                                                                                  : nullptr;
        DamageGauge(c, look, h.gauge, health && WholeOf(*health) == 1 ? health->v : -1, h.part.id);
    }
}
} // namespace

namespace
{
// (THE SHARED LB DRAWER, h2_lb.h: while LB is held or the weapon groups are edited, to the box's left; h2_drawer.h where) the drawer of a box
// w x h px, into `e`; one that shuts keeps its place until the outline is back at the box (h2_grow.cpp ElementOut::shuts)
void SeatOf(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, float W, float H, float w, float h)
{
    float edge = 0;
    const bool corner = row.home == Home::BottomRight && EdgeGap(*in.layout, row.home, H, edge);
    DrawerBox b;
    b.x1 = W - edge - p.Reach(2), b.x0 = b.x1 - w;
    if (corner)
        b.rim = e.rim, b.perch = e.perch > 0 ? b.x1 - e.perch : 0;
    b.y1 = BoxFoot(b.rim, b.x0 - p.Reach(0), W - edge, H - edge) - p.Reach(3), b.y0 = b.y1 - h; // (where the frame stands it)
    const DrawerSeat open = WeaponsDrawer(p, in, m, u, b);
    const bool shuts = !open.Open() && e.seat.Open() && e.wasShown && e.grow.has && !e.grow.shut;
    if (!shuts)
        e.seat = open;
    e.shuts[0] = shuts ? e.seat.left : 0, e.shuts[1] = shuts ? e.seat.rise : 0;
}
} // namespace

// (its rows' width whichever of them stands at a cut corner, so no row more or less is another width)
float WideWeapons(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u)
{
    std::vector<WRow> list;
    float w = 0, h = 0;
    Trim& kept = EndsOf(e).own;
    const uint64_t key = RowsKey(m, row, e, in, p, u);
    if (kept.Find(key, w, h))
        return w;
    RowsOf(m, list, nullptr);
    if (list.empty())
        return kept.Put(key, 0, 0);
    const float ur = RowUnitKept(m, row, e, in, p, u);
    RowsLay lay;
    const RowsFit f = FitAt(p, in, m, row, e, list, u, ur, CloseUp(p, in, m, row, e, list, u), lay);
    w = std::max(f.w, std::min(BesideArch(p, in, m, row, e), RowsNeed(p, in, m, list, ur, row.w * u, f.tight, 0, true, LeastPx(e, u), f.off)));
    return kept.Put(key, w + p.Reach(0) + p.Reach(2), 0);
}

Size MeasureWeapons(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, float, float W, float H, int)
{
    StepDamage(m, EndsOf(e), in.damage);
    Size s;
    const RowsLay lay = RowsLayout(p, u, 1); // (first: its type made while it is not shown, h2_kinds.h KindFns::measure)
    const bool bare = m.weapons.guns.empty() && m.weapons.launchers.empty() && m.weapons.gone.empty();
    const bool edits = GroupsOpen(m); // (the weapon groups: a ship without a weapon says so, h2_groupedit.h)
    if (!edits && bare)
    {
        e.seat = {}, e.shuts[0] = e.shuts[1] = 0;
        s.none = "no weapons";
        return s;
    }
    float w = row.w * u, h = lay.H;
    int drawn = 1;
    if (!e.noneKnown) // (hidden whole: no word measured)
        RowsSize(m, row, e, in, p, u, w, h, drawn);
    if (edits && (bare || !(h > 0)))
        h = lay.H, w = std::max(e.perch + kDrawerJoint * u, WidthAs(p, kRoleGunRow, kNoWeapons, lay.gunPx) + 2 * lay.inset + 8 * u); // (its one line)
    if (!(h > 0))
    {
        e.seat = {}, e.shuts[0] = e.shuts[1] = 0;
        s.none = "no weapon's words read";
        return s;
    }
    s.w = w + p.Reach(0) + p.Reach(2), s.h = h + p.Reach(1) + p.Reach(3), s.rows = std::max(1, drawn), s.wFrom = row.w * u;
    SeatOf(m, row, e, in, p, u, W, H, w, h);
    s.drawer = e.shuts[0] > 0 ? 0 : e.seat.left, s.w += e.seat.left, s.h += e.seat.rise;
    return s;
}

void KeysWeapons(const Model& m, const ElementOut& e, Hash& k, Hash&, Hash& l)
{
    LbFaceKey(m, k); // (the LB layer's face in the key column)
    LbBandKeys(m, k); // (... and its drawer's)
    k.F(e.seat.left).F(e.seat.rise).F(e.seat.foot).F(e.seat.over).I(e.seat.under ? -e.seat.rows : e.seat.rows);
    const Weapons& w = m.weapons;
    k.Fact(w.active).I(static_cast<int64_t>(w.guns.size())).I(static_cast<int64_t>(w.launchers.size()));
    // (a weapon's state as its row stands: damaged or lost, never its health - its meter's, a live slot - nor its stage, its
    // picture's poses (h2_damage.h); a zone's slow wear makes no block again)
    const LiveEnds* ends = static_cast<const LiveEnds*>(e.kindState.get());
    const DamageLook* look = ends ? ends->damageLook : nullptr;
    k.I(look ? static_cast<int64_t>(DamageLookKey(*look)) : 0);
    auto state = [&](const Fact<float>& health) {
        const int whole = WholeOf(health);
        k.I(whole), l.I(whole == 1 ? HealthPct(health) : 0);
    };
    for (const Gun& g : w.guns)
        k.Fact(g.name).Fact(g.group).I(GunOff(w, g) ? 1 : 0).Fact(g.arcRight).Fact(g.arcLeft).Fact(g.bears), state(g.health), l.I(ReloadKey(g.refire, g.since, m.given.motion));
    for (const Launcher& x : w.launchers)
        k.Fact(x.kind).Fact(x.munition).I(static_cast<int>(x.rounds.k)).I(HasMany(x.rounds)), state(x.health);
    for (const LostWeapon& x : w.gone)
        k.I(HasMany(x.rounds)).Fact(x.launcher).Fact(x.at).Fact(x.name).Fact(x.group).Fact(x.kind).I(static_cast<int>(x.rounds.k)), l.Fact(x.rounds);
    if (look) // (its unrest by its steps, a hit and a loss each frame)
        l.I(static_cast<int64_t>(ends->damage.Key(*look, m.given.t, m.given.motion)));
    k.Fact(m.input.fire.glyph).Fact(m.input.fire.key).Fact(m.input.launch.glyph).Fact(m.input.launch.key).Fact(m.input.family);
    // (the torpedo row's and the slots' keys: a dropper's row)
    k.Fact(m.input.torpedo.glyph).Fact(m.input.torpedo.key);
    for (const Binding& b : m.input.slots)
        k.Fact(b.glyph).Fact(b.key);
    for (const Launcher& x : w.launchers)
        l.Fact(x.rounds).Fact(x.ready).I(ReloadKey(x.refire, x.since, m.given.motion));
}

// its rows (RowsOf) from the outline's top, the content's ends `in` inside its sides (the left one for every row the most a cut corner moves any row in:
// the columns stay one; the right one each row's own); a row's parts on its middle - its key's chip, its group's mark, its
// name, its count by its ink's right end (the count's place kept in the element for the live frames)
void PaintWeapons(Ctx& c)
{
    Painter& p = c.p;
    const Model& m = c.m;
    // (THE SHARED LB DRAWER, h2_lb.h: while LB is held a drawer at the outline's left (h2_drawer.h: SeatOf), the rows right of it)
    const DrawerSeat& seat = c.e.seat;
    const float xo = c.e.x0 + p.Reach(0), yo = c.e.y0 + p.Reach(1);
    const float u = RowUnitKept(m, *c.e.row, c.e, c.in, p, c.u), x0 = xo + seat.left, y0 = yo + seat.rise, x1 = c.e.x1 - p.Reach(2), y1 = c.e.y1 - p.Reach(3);
    const float in = PanelGaps(p, u).inset, cx0 = x0 + in, cx1 = x1 - in;
    LiveEnds& ends = EndsOf(c.e);
    if (c.chrome)
    {
        std::vector<WRow> rows;
        RowsOf(m, rows, &c);
        RowsLay lay;
        const RowsFit fit = FitAt(p, c.in, m, *c.e.row, c.e, rows, c.u, u, CloseUp(p, c.in, m, *c.e.row, c.e, rows, c.u), lay);
        lay = RowsLayout(p, u, rows.size(), fit.off);
        const RowCols k = ColsOf(p, c.in, m, rows, u, fit.tight);
        const std::vector<std::vector<std::wstring>> names = RowsLines(p, m, rows, k, lay, x1 - x0, u, LeastPx(c.e, c.u));
        const DrawerStep step = StepOf(seat, x0, y0, x1, y1);
        const std::vector<P> outline = Stepped(p.Outline(xo, yo, x1, y1), step, kStepCut * c.u);
        const DrawerBox own{x0, y0, x1, y1};
        p.HousePanel(xo, yo, x1, y1, &step, &own);
        // (its drawer shown - or on its way back, Frame::Grow keeps it so until then - its rows stand with its right edge, the
        // screen's, so the drawer comes out from under the outline's left edge and goes back under it: h2_grow.h's one rule,
        // Framed::fromRight; else it grows as it did)
        if (!p.Out().frames.empty() && seat.Open())
        {
            Framed& f = p.Out().frames.back();
            f.fromRight = true;
            if (step.Any())
                f.stepX = x0, f.stepY = seat.rise > 0 ? y0 : 0;
        }
        if (seat.Open() && !(c.e.shuts[0] > 0 || c.e.shuts[1] > 0)) // (one that shuts: what it held goes back with its outline, h2_grow.h)
        {
            const InDrawer held(p.Out());
            c.e.holds = GroupsOpen(m) ? 2 : 1; // (LB's band and the groups' editor, one after the other: they cross)
            // (the card's drawer's line, where the two meet)
            if (seat.over > 0)
                p.Line({{x0 + in, y0}, {x0 + seat.over - in, y0}}, 1.0f, kFamIce, 0.35f);
            else
                p.Line({{x0, y0 + in}, {x0, std::min(y0 + seat.foot, y1) - in}}, 1.0f, kFamIce, 0.35f);
            LbBand(c, "weapons", xo, yo, x0 + seat.over, y0 + seat.foot);
        }
        if (rows.empty())
        {
            RoleAs vo(p, kRoleGunRow);
            p.Word((x0 + x1) / 2, y0 + lay.Mid(0, u), kNoWeapons, lay.gunPx, "mm", 0.75f, 10 + kFamKeyGrey);
        }
        const float left = RowsLeft(p, outline, lay, rows.size(), cx0, y0, u), nw = k.count;
        ends.counts = ends.rings = 0, ends.hurt.clear();
        float gaugeEnd = cx1; // (every row's meter as long: the names' room of the row that has the least, its count's start)
        char path[64];
        bool lbGroupDone = false; // (A's face, h2_lb.h LbWeaponsKey: the active group's first row only)
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const WRow& r = rows[i];
            const float mid = y0 + lay.Mid(i, u), half = (lay.h[i] - lay.under[i]) / 2, chipY = mid - lay.chipH / 2;
            if (!seat.Open()) // (beside its open drawer a row is at its place at once: a row's way is a band across the whole panel, h2_grow.h, and would cut that drawer's lines)
                c.e.kept.rows.push_back({Hash().I(r.src).I(r.ids.empty() ? r.at : static_cast<int64_t>(r.ids[0])).h, y0 + lay.Top(i, u)});
            // (a damaged or lost weapon's: all that stands on its row goes into its picture, below. A lost one keeps no key and no
            // group's mark, their columns empty; while its loss runs its row is painted as it was, for the picture it tears)
            const DamageHold hold(p);
            const DamageLife* life = r.whole && ends.damageLook ? ends.damage.Last(r.ids) : nullptr;
            const bool losing = r.whole == 2 && life && LossAge(*ends.damageLook, *life, m.given.t, m.given.motion) >= 0;
            const Binding* key = r.whole != 2 || losing ? r.key : nullptr;
            const bool lbDisr = r.src == kWrSrcLauncher && r.at >= 0 && r.at < static_cast<int>(m.weapons.launchers.size()) &&
                                m.weapons.launchers[static_cast<size_t>(r.at)].kind.Has() &&
                                m.weapons.launchers[static_cast<size_t>(r.at)].kind.v == kLaunchDisruptor;
            const int lbGlyph = key ? LbWeaponsKey(c.in, m, key == &m.input.fire && !lbGroupDone, lbDisr) : -1;
            std::optional<InDrawer> face; // (the active group's key, the disruptor's, and LB's in their places: they cross, h2_grow.h)
            if (key && ((key == &m.input.fire && !lbGroupDone && r.whole != 2) || (lbDisr && !p.Out().also.Any())))
                face.emplace(p.Out(), lbDisr ? &Lists::also : &Lists::face), c.e.whose = Hash().I(static_cast<int64_t>(c.e.whose)).I(lbDisr).I(lbGlyph).h | 1;
            lbGroupDone = lbGroupDone || (key == &m.input.fire && r.whole != 2);
            if (key && ShoulderRow(m, r))// (his shoulders: the torpedoes on LB + RB, h2_lb.h LbShoulderChip)
            {
                const float sw = LbShoulderChip(p, m, 0, 0, false);
                LbShoulderChip(p, m, left + std::max(0.0f, (k.key - sw) / 2), chipY, true);
            }
            else if (lbGlyph >= 0) // (the chord's chip centred in the key column, ">>" in the gap before the group's mark)
            {
                Binding gb;
                gb.glyph.Set(lbGlyph);
                const float kx = left + std::max(0.0f, (k.key - RowChipW(p, c.in, m, gb)) / 2);
                float cw = 0;
                if (!RowChip(p, c.in, m, gb, kx, chipY, true, cw))
                    cw = p.Chip(kx, chipY, GlyphWord(lbGlyph), kFamKeyGrey);
                p.Word(std::max(kx + cw, left + k.key) + 1 * u, mid, L">>", 10 * u, "lm", 1.0f);
            }
            else if (key)
            {
                bool unk = false;
                const std::wstring kw = KeyWord(*key, unk);
                if (unk)
                    c.Unknown(KeyPath(m.input, key, path, sizeof path));
                // (one key column, every chip centred across it on its shared middle whatever its width - the maintainer,
                // 6 Dec: "The button prompts should be centered in their row", then "You call this centered?" at chips
                // set flush right; the group's mark its own column after it, the names one left edge: ColsOf)
                const float cw0 = RowChipW(p, c.in, m, *key);
                float kx = kw.empty() ? left : left + std::max(0.0f, (k.key - cw0) / 2);
                // (held, not tapped: his shoulders' RB - "HOLD [RB]", the word BEFORE the chip (9 Dec 05:06) in the room the
                // row already has, never a wider column (04:5x: no gun row hidden): the pair centred in the key column when it
                // holds both (the both-shoulders chip's width); else the chip moved right of the word into the row's empty
                // group cell, no further than the group's mark or the name; what still does not fit: the word smaller, then
                // under its sign, the row so much higher - RowCols::hold)
                const bool held = !kw.empty() && HeldKey(m, *key);
                if (held && !(k.hold > 0))
                {
                    const float hw = LbHoldW(p), xMax = left + k.key + (fit.tight ? 0 : 8 * u); // (closer, the ring's rim stands there)
                    kx = cw0 + hw <= k.key ? left + (k.key - cw0 - hw) / 2 + hw : std::max(kx, std::min(left + hw, xMax - cw0));
                }
                float cw = 0;
                if (!kw.empty() && !RowChip(p, c.in, m, *key, kx, chipY, true, cw))
                    cw = p.Chip(kx, chipY, kw, kFamKeyGrey);
                if (cw > 0 && held && k.hold > 0)
                    LbHoldBelow(p, kx, chipY, cw, lay.chipH);
                else if (cw > 0 && held && !LbHoldMark(p, kx, chipY, cw, lay.chipH, kx - left))
                    c.e.pending.push_back(kHoldLost + h2text::Utf8(r.name));
            }
            face.reset();
            const float groupX = roundf(left + (k.key > 0 ? k.key + k.gap : 0) + k.group / 2), groupY = roundf(mid);
            if (r.whole != 2 && r.at >= 0 && ends.rings < LiveEnds::kCounts)
            {
                const int n = ends.rings++;
                ends.ringX[n] = groupX, ends.ringY[n] = groupY, ends.ringR[n] = p.RingR(), ends.ringSrc[n] = r.src, ends.ringAt[n] = r.at;
            }
            if (r.group >= 0 && (r.whole != 2 || losing))
                p.GroupMark(groupX, groupY, r.group, r.held);
            const float nx = left + k.name;
            const float rowEnd = p.KeepIn(outline, cx1, mid - lay.rowH / 2, mid + lay.rowH / 2, in, -1);
            float end = rowEnd;
            if (r.count)
            {
                const float ax = p.KeepIn(outline, cx1, mid - lay.ammo.H() / 2, mid + lay.ammo.H() / 2, in, -1) + EndBearing(p, kRoleAmmo, L"0", kWeapAmmo * u);
                const float ay = mid - (lay.ammo.top + lay.ammo.foot) / 2;
                end = ax - k.Count(r) - k.countGap;
                if (ends.counts < LiveEnds::kCounts)
                {
                    const int n = ends.counts++;
                    ends.countX[n] = ax, ends.countY[n] = ay, ends.countSrc[n] = r.gone < 0 ? r.src : static_cast<int>(kWrSrcGone), ends.countAt[n] = r.gone < 0 ? r.at : r.gone;
                    ends.countDim[n] = r.whole == 2;
                }
                if (r.gone < 0 && m.weapons.launchers[static_cast<size_t>(r.at)].rounds.IsUnknown()) // (its part: the count's room ("888"), set from its right end)
                {
                    snprintf(path, sizeof path, "weapons.launchers[%d].rounds", r.at);
                    c.UnknownAt(path,{kPartNumber, ax - nw, ay + lay.ammo.top, ax, ay + lay.ammo.foot, kFamIce, "AMMO"});
                }
            }
            if (HasArc(m, r))
            {
                const ArcLay arc(lay, u);
                PaintArc(p, m.weapons.guns[static_cast<size_t>(r.at)], arc, end, mid + lay.rowH / 2, u);
                end -= arc.Cost();
            }
            gaugeEnd = std::min(gaugeEnd, end);
            RoleAs vo(p, kRoleGunRow);
            const float namePx = lay.px[i];
            const Cap nameCap = namePx == lay.gunPx ? lay.gun : CapOf(p, kRoleGunRow, namePx);
            const float under = lay.lines[i] * lay.more, ny = mid - (nameCap.top + nameCap.foot + under) / 2; // (`under`: its further lines' room)
            const std::vector<std::wstring>& name = names[i];
            if (lay.lines[i] >= kNameMost)
                c.e.pending.push_back(kNameLines + h2text::Utf8(r.name) + " in " + std::to_string(lay.lines[i] + 1));
            const auto say = [&](auto&& word) { // (a line at a time, each `more` under the one before)
                for (size_t l = 0; l < name.size(); ++l)
                    word(ny + static_cast<float>(l) * lay.more, name[l]);
            };
            if (r.whole) // (a damaged or lost weapon: what the live frames below show on its row)
            {
                LiveEnds::Hurt h;
                const DamageLook* look = ends.damageLook;
                const Fact<float>* health = r.whole != 1 || r.at < 0   ? nullptr
                                            : r.src == kWrSrcGun       ? &m.weapons.guns[static_cast<size_t>(r.at)].health
                                                                       : &m.weapons.launchers[static_cast<size_t>(r.at)].health;
                h.ids = r.ids, h.src = r.src, h.at = r.at;
                h.part.id = r.ids[0], h.part.letter = lay.gun.H() + under;
                h.part.x0 = left - 2 * u, h.part.y0 = mid - half, h.part.x1 = rowEnd + 2 * u, h.part.y1 = mid + half;
                h.part.name = nx - 4 * u, h.part.free0 = x0 + 3 * u;
                h.part.free1 = r.count ? end + 4 * u : rowEnd; // (its first number)
                // (its meter: across its name's room - its end the box's one, set after the rows: gaugeEnd - under its name's
                // own lowest ink - below a descender where it has one - in the ground down to the next row's top: no letter
                // of that row's name stands so high, its chips stand left of its name)
                const Cap ink = CapOf(p, kRoleGunRow, namePx, name.empty() ? L"H" : name.back().c_str());
                h.gauge = {nx, end, ny + under + ink.foot, mid + half - lay.rowH, mid + half + lay.gap};
                if (look && (health || losing)) // (a lost one's as it stood: its key, its group, its name)
                {
                    say([&](float y, const std::wstring& s) { p.Word(nx, y, s, namePx, "la", r.tier); });
                    DamageTake(p, hold, *look, h.part, losing, h.picture);
                }
                if (r.whole == 2)
                {
                    const DamageLook& d = DamageOf(look);
                    say([&](float y, const std::wstring& s) { p.WordIn(kAlarmRed, false, nx, y, s, namePx, "la", d.name); });
                    DamageLeave(p, hold, d, false, h.picture);
                    say([&](float y, const std::wstring& s) {
                        const float line = roundf(mid - under / 2) + roundf(u) + roundf(y - ny);
                        StrikeOut(p, d, {nx - d.over * u, line}, {nx + p.Width(s, namePx) + d.over * u, line}, h.picture);
                    });
                }
                ends.hurt.push_back(std::move(h));
                if (look || r.whole == 2)
                    continue;
            }
            say([&](float y, const std::wstring& s) { p.Word(nx, y, s, namePx, "la", r.tier); });
        }
        for (LiveEnds::Hurt& h : ends.hurt) // (one length a meter in the box: the same health reads the same on every row)
            h.gauge.x1 = gaugeEnd;
    }
    PaintHurt(c, ends); // (under the counts: no number is ever covered)
    // the counts (live): each counted row's, at the place its chrome kept (a launcher's rounds dimmed while it reloads; a damaged
    // one's always: its health is its meter's, OW 1810)
    const DamageLook& damage = DamageOf(ends.damageLook);
    for (int n = 0; n < ends.counts; ++n)
    {
        const Fact<int>* v = nullptr;
        float tier = 1;
        if (ends.countSrc[n] == kWrSrcLauncher && ends.countAt[n] >= 0 && static_cast<size_t>(ends.countAt[n]) < m.weapons.launchers.size())
        {
            const Launcher& L = m.weapons.launchers[static_cast<size_t>(ends.countAt[n])];
            v = &L.rounds, tier = L.ready.Has() && !L.ready.v ? 0.75f : 1.0f;
        }
        else if (ends.countSrc[n] == kWrSrcGone && ends.countAt[n] >= 0 && static_cast<size_t>(ends.countAt[n]) < m.weapons.gone.size())
            v = &m.weapons.gone[static_cast<size_t>(ends.countAt[n])].rounds;
        if (!v)
            continue;
        if (ends.countDim[n])
            tier = damage.count;
        RoleAs vo(p, kRoleAmmo);
        if (v->Has())
            c.Live(ends.countX[n], ends.countY[n], std::to_wstring(v->v), kWeapAmmo * u, "ra", tier);
        else if (v->IsUnknown())
            c.Live(ends.countX[n], ends.countY[n], L"", kWeapAmmo * u, "ra", tier); // (no word, its slot kept)
    }
    for (int n = 0; n < ends.rings; ++n)
    {
        const size_t at = static_cast<size_t>(ends.ringAt[n]);
        const Weapons& w = m.weapons;
        if (ends.ringSrc[n] == kWrSrcGun ? at < w.guns.size() : at < w.launchers.size())
            ends.ringSrc[n] == kWrSrcGun ? PaintReload(c, w.guns[at].refire, w.guns[at].since, ends.ringX[n], ends.ringY[n], ends.ringR[n])
                                         : PaintReload(c, w.launchers[at].refire, w.launchers[at].since, ends.ringX[n], ends.ringY[n], ends.ringR[n]);
    }
    for (const LiveEnds::Hurt& h : ends.hurt) // (last: light that comes and goes, and no number's slot moves for it)
        DamageFlash(c, damage, h.part, ends.damageLook ? ends.damage.Last(h.ids) : nullptr, h.picture);
}
} // namespace h2
