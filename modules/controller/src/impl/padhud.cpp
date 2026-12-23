// The pad HUD layer over the game's HUD: glyph badges, contextual button legend, status line and world prompts.
#include "padhud.h"

#include "game/hudsize.h"
#include "game/fl.h"
#include "game/aim.h"
#include "game/apmode.h"
#include "ui/views.h"
#include "game/ai.h"
#include "game/contextact.h"
#include "game/maneuverbar.h"
#include "game/flight.h"
#include "game/gamefont.h"
#include "game/gamekeys.h"
#include "game/glyphset.h"
#include "game/render.h"
#include "game/space.h"
#include "ui/glyphs.h"
#include "ui/hudplaces.h"
#include "ui_buttons.h"
#include "host.h"
#include "log.h"
#include "str.h"
#include "text.h"
#include "ui/ui.h"
#include "ui/uiopt.h"

#include <algorithm>
#include <sstream>

// (ASCII only: the build reads the sources as cp1252, so non-ASCII text goes in as \u escapes)
namespace padhud
{
static bool g_enabled = true; // debug `padhud off`
static bool g_modal = false;
static Context g_ctx;

constexpr wchar_t kDot = L'\u00B7'; // the status line's separator

// ---------------------------------------------------------------- what the layer shows (read in Update)
struct Legend
{
    const wchar_t* title = nullptr;
    struct Row
    {
        presets::Action action;
        glyphs::Id btn;
        int press; // the slot the action sits in (presets::Find), marked when it is no tap (presets::PressMark)
        std::wstring label;
        int count = -1; // -1 none
    };
    std::vector<Row> rows;
};
struct Shown
{
    bool combat = false;
    bool targetValid = false, targetDockable = false, targetHostile = false, targetLoot = false;
    float targetDist = 0;
    std::wstring targetName;
    float targetPos[3] = {};
    bool dockInRange = false;
    bool lootInReach = false;
    float lootPos[3] = {};
    // the tractor's rows name what they pull: the nearest loot in reach and its range, how many
    // lie in reach, the targeted loot in reach (A tractors it; out of reach A flies to it)
    std::wstring lootName, lootDist;
    int lootCount = 0;
    bool targetLootReach = false;
    contextact::Does context = contextact::Does::Nothing; // what A does now
    int enemies = 0; // hostiles within the targeting press's reach (ctl::NearbyEnemy: RS takes what is ahead, then them)
    bool cruiseCharging = false, cruising = false;
    float chargeLeft = 0;
    int maneuverOp = -1; // the player's running maneuver (space::Pilot op): the bar lights that button
    int missiles = -1, nanobots = -1, batteries = -1, cms = -1, mines = -1;
    std::wstring status; // the status line (empty: none)
    Legend legend;
};
static Shown g_s;

static std::wstring Upper(std::wstring s) { return str::Upper(std::move(s)); }

static std::wstring Dist(float m)
{
    wchar_t buf[32];
    if (m >= 1000)
        swprintf_s(buf, L"%.1f KM", m / 1000);
    else
        swprintf_s(buf, L"%.0f M", m);
    return buf;
}

static std::wstring Sep() { return std::wstring(L" ") + kDot + L" "; }

// The wait reason the autopilot exposes through its objective run's sub-action (autopilot_impl.h Action).
static const wchar_t* WaitReason() { return views::ApWaitReason(); }

// The button an action is shown with and its slot: the stick for the hand-back (the spec's "LS HAND BACK"; B does it too), else
// the one the table shows first.
static bool Button(presets::Action a, glyphs::Id& btn, int& press)
{
    const presets::Table& t = g_ctx.table;
    if (a == presets::Action::Handback)
        for (glyphs::Id s : {glyphs::LS, glyphs::RS})
            if (t.b[s].tap == a)
                return btn = s, press = 0, true;
    return presets::Find(t, a, btn, press);
}

static void AddRow(Legend& l, presets::Action a, const std::wstring& label, int count = -1)
{
    glyphs::Id btn;
    int press;
    if (!Button(a, btn, press)) // not bound in this preset: not offered
        return;
    for (const Legend::Row& r : l.rows)
        if (r.btn == btn && r.press == press)
            return; // one row per button and slot (a preset may bind two of the sheet's actions to one button)
    if (l.rows.size() >= 9)
        return;
    l.rows.push_back({a, btn, press, label, count});
}

// X: everything in the tractor's reach (USER_COLLECT_LOOT) - TRACTOR ALL n; one item that A does not name (a target that
// is not it), by its name and range (as HUD 2's TractorCtx)
static void TractorAllRow(Legend& l)
{
    if (g_s.lootCount > 1)
        AddRow(l, presets::Action::Tractor, L"TRACTOR ALL " + std::to_wstring(g_s.lootCount));
    else if (g_s.lootCount == 1 && g_s.targetValid && !g_s.targetLootReach && !g_s.lootName.empty())
        AddRow(l, presets::Action::Tractor, L"TRACTOR " + g_s.lootName + Sep() + g_s.lootDist);
}

// a targeting press, by what it does now
static void TargetRow(Legend& l, presets::Action a) { AddRow(l, a, presets::TargetPressWord(a, g_s.targetValid, g_s.enemies > 0)); }

void Update(float, const Context& c)
{
    g_ctx = c;
    if (!c.active && !c.line)
        return;
    const uiopt::UiOptions& o = uiopt::Get();

    // The target and the loot around (space::Contacts is memoised in the frame)
    g_s = Shown();
    const aim::Target t = aim::Current();
    const u32 tid = fl::TargetId();
    ai::Self self;
    const bool haveSelf = ai::ReadSelf(self);
    g_s.nanobots = haveSelf ? self.nanobots : -1;
    g_s.batteries = haveSelf ? self.batteries : -1;
    g_s.cms = space::PlayerCountermeasures();
    g_s.mines = space::PlayerMines(); // (INT-HOST: the mine droppers' ammo, as the countermeasures)
    g_s.missiles = -1;
    for (const space::Weapon& w : space::PlayerWeapons())
        if (w.homing && w.ammo >= 0)
            g_s.missiles = std::max(0, g_s.missiles) + w.ammo;
    const float dockRange = space::DockRange();
    float nearestLoot = 1e30f;
    bool anyHostileNear = false;
    for (const space::Contact& k : space::Contacts())
    {
        if (k.id == tid && tid)
        {
            g_s.targetValid = true;
            g_s.targetDockable =
                k.dock || (k.type & (space::kTradelaneRing | space::kJumpGate | space::kJumpHole)) != 0;
            g_s.targetLoot = (k.type & space::kLoot) != 0;
            g_s.targetDist = k.distance;
            memcpy(g_s.targetPos, k.pos, sizeof(k.pos));
            g_s.targetName = Upper(k.ship ? space::SpeakerName(k.id) : text::Ids(k.nameIds));
            g_s.dockInRange = g_s.targetDockable && dockRange > 0 && k.distance <= dockRange;
        }
        if (k.ship && attitude::Hostile(k.attitude) && k.attitudeAsked && k.distance < 4000 &&
            (k.targetsPlayer || k.distance < 2000))
            anyHostileNear = true;
        if (aim::NearbyEnemy(k))
            ++g_s.enemies;
        const bool lootReach = (k.type & space::kLoot) && haveSelf && self.tractorRange > 0 &&
                               k.distance <= self.tractorRange && k.lootFits != 0; // (the hold has room for it)
        if (lootReach)
        {
            ++g_s.lootCount;
            if (k.id == tid)
                g_s.targetLootReach = true;
        }
        if (lootReach && k.distance < nearestLoot)
        {
            nearestLoot = k.distance;
            g_s.lootInReach = true;
            memcpy(g_s.lootPos, k.pos, sizeof(k.pos));
            g_s.lootName = Upper(text::Ids(k.nameIds));
            g_s.lootDist = Dist(k.distance);
        }
    }
    g_s.context = contextact::Of({g_s.targetValid, g_s.targetDockable, g_s.targetLootReach, g_s.lootInReach}, [] { return maneuverbar::Takes(ai::OpGoto); });
    g_s.targetHostile = t.valid && t.hostile;
    g_s.combat = g_s.targetHostile || anyHostileNear;
    flight::Model fm;
    if (flight::ReadModel(fm) && fm.cruiseEngaged)
    {
        g_s.cruiseCharging = fm.cruiseChargeTime > 0 && fm.cruiseChargeElapsed < fm.cruiseChargeTime;
        g_s.cruising = !g_s.cruiseCharging;
        g_s.chargeLeft = std::max(0.0f, fm.cruiseChargeTime - fm.cruiseChargeElapsed);
    }
    space::Pilot pilot;
    if (space::ReadPilot(pilot))
        g_s.maneuverOp = pilot.op;

    // The status line (ap_status_line)
    if (o.apStatusLine)
    {
        std::wstring s;
        if (c.autopilot)
        {
            s = L"AUTOPILOT";
            const apmode::Mode m = views::ApMode();
            if (m != apmode::Mode::Off)
            {
                s += Sep() + apmode::Verb(m);
                if (views::ApTarget() && views::ApTarget() == tid && !g_s.targetName.empty())
                    s += L" " + g_s.targetName;
                else if (views::ApTarget())
                {
                    const std::wstring n = Upper(space::SpeakerName(views::ApTarget()));
                    if (!n.empty())
                        s += L" " + n;
                }
                if (views::ApTarget() && views::ApTarget() == tid && g_s.targetValid)
                    s += Sep() + Dist(g_s.targetDist);
            }
            else if (views::ApObjectiveOn())
                s += Sep() + L"MISSION";
            if (const wchar_t* why = WaitReason())
                s += Sep() + why;
            if (c.line && views::ApKeyWorks()) // (the pad's buttons stand in the legend)
                s += Sep() + gamekeys::Autopilot() + L": TAKE CONTROL";
        }
        else if (c.turret)
            s = L"TURRET VIEW";
        else if (g_s.cruiseCharging)
        {
            s = L"CRUISE" + Sep() + L"CHARGING";
            if (g_s.targetValid && !g_s.targetName.empty())
                s += Sep() + g_s.targetName + Sep() + Dist(g_s.targetDist);
        }
        g_s.status = s;
    }

    if (!c.active) // (keyboard and mouse: the line alone)
        return;

    // The legend (button_legend): the state's items as the spec lists them, each resolved to its button in the
    // active preset (an action the preset does not bind is left out)
    if (o.buttonLegend == 0 && c.flying)
    {
        Legend& l = g_s.legend;
        if (views::ApSteers())
        {
            l.title = L"AUTOPILOT";
            const size_t was = l.rows.size(); // (TAKE CONTROL: HUD 2's word for it, hud2_data.cpp; one row: the autopilot's own button ends it the
            AddRow(l, presets::Action::Handback, L"TAKE CONTROL"); // same way, shown only where the preset binds no hand-back)
            if (l.rows.size() == was)
                AddRow(l, presets::Action::Autopilot, L"TAKE CONTROL");
            AddRow(l, presets::Action::GoalPanel, L"GOALS");
            AddRow(l, presets::Action::Fire, L"FIRE");
            AddRow(l, presets::Action::FireGroup1, L"FIRE GROUP 1"); // (an action the table does not bind is left out)
            AddRow(l, presets::Action::FireGroup2, L"FIRE GROUP 2");
        }
        else if (c.turret)
        {
            l.title = L"TURRET VIEW";
            AddRow(l, presets::Action::Steer, L"AIM");
            AddRow(l, presets::Action::Fire, L"FIRE");
            AddRow(l, presets::Action::Throttle, L"THROTTLE / STRAFE");
            AddRow(l, presets::Action::Turret, L"EXIT TURRET");
        }
        else if (g_s.combat)
        {
            l.title = L"COMBAT";
            if (o.weaponGroups == 2)
            {
                AddRow(l, presets::Action::FireGroup1, L"FIRE GROUP 1");
                AddRow(l, presets::Action::FireGroup2, L"FIRE GROUP 2");
            }
            else
            {
                wchar_t fire[32];
                if (o.weaponGroups == 1)
                    swprintf_s(fire, L"FIRE GROUP %d", c.weaponGroup);
                else
                    wcscpy_s(fire, L"FIRE");
                AddRow(l, presets::Action::Fire, fire);
            }
            AddRow(l, presets::Action::Afterburner, L"AFTERBURNER");
            AddRow(l, presets::Action::Missile, L"MISSILE", g_s.missiles);
            TargetRow(l, presets::Action::TargetSmart);
            TargetRow(l, presets::Action::NextEnemy);
            TargetRow(l, presets::Action::TargetNearest);
            AddRow(l, presets::Action::Nanobot, L"NANOBOTS", g_s.nanobots);
            AddRow(l, presets::Action::Battery, L"BATTERY", g_s.batteries);
            AddRow(l, presets::Action::Cm, L"COUNTERMEASURE", g_s.cms);
            AddRow(l, presets::Action::Mine, L"MINE", g_s.mines);
            AddRow(l, presets::Action::Reverse, L"REVERSE");
        }
        else if (g_s.cruising)
        {
            AddRow(l, presets::Action::FreeFlight, L"CANCEL CRUISE");
            if (g_s.targetDockable)
                AddRow(l, presets::Action::Context, L"DOCK AT " + g_s.targetName);
            AddRow(l, presets::Action::TargetPicker, L"TARGETS");
        }
        else if (g_s.targetValid)
        {
            if (g_s.targetDockable)
                AddRow(l, presets::Action::Context, L"DOCK AT " + g_s.targetName);
            else if (g_s.targetLootReach)
                AddRow(l, presets::Action::Context, L"TRACTOR " + g_s.targetName + Sep() + Dist(g_s.targetDist));
            else if (g_s.context == contextact::Does::Goto)
                AddRow(l, presets::Action::Context, L"GOTO " + g_s.targetName); // (the game's word, ids 3051: h2_buttonnames.h kBnGoto)
            TractorAllRow(l);
            AddRow(l, presets::Action::Cruise, L"CRUISE");
            AddRow(l, presets::Action::TargetPicker, L"TARGETS");
            TargetRow(l, presets::Action::TargetSmart);
            AddRow(l, presets::Action::Hub, L"MAP");
        }
        else
        {
            // (A with no target: the nearest loot, ContextAction)
            if (g_s.lootInReach && !g_s.lootName.empty())
                AddRow(l, presets::Action::Context, L"TRACTOR " + g_s.lootName + Sep() + g_s.lootDist);
            TractorAllRow(l);
            TargetRow(l, presets::Action::TargetSmart);
            TargetRow(l, presets::Action::TargetNearest);
            AddRow(l, presets::Action::TargetPicker, L"TARGETS");
            AddRow(l, presets::Action::Cruise, L"CRUISE");
            AddRow(l, presets::Action::Hub, L"MAP");
        }
        // the autopilot's own prompts only for players who use it (ap_hints / used once)
        if (!views::ApSteers() && (c.apKnown || c.autopilot) && !c.turret)
            AddRow(l, presets::Action::Autopilot, c.autopilot ? L"TAKE CONTROL" : L"AUTOPILOT"); // (the standard's word for leaving the autopilot, OW 2439)
    }
}

// ---------------------------------------------------------------- fonts (the game's own: core\game\gamefont)
static render::Font g_font, g_small;
static int g_fontPx = 0, g_smallPx = 0;
static void* g_fontDev = nullptr;

static bool Fonts(int px, int smallPx, void* dev)
{
    if (g_font.texture && g_fontPx == px && g_smallPx == smallPx && g_fontDev == dev)
        return true;
    // Agency FB (the HUD's labels) when the game's fonts load, else Segoe UI, a little smaller to read alike
    const bool game = gamefont::Load();
    const float k = game ? 1.0f : 0.85f;
    if (!render::BuildFont(g_font, gamefont::LabelFace(), static_cast<int>(px * k), 700, glyphset::Base()) ||
        !render::BuildFont(g_small, gamefont::LabelFace(), static_cast<int>(smallPx * k), game ? 700 : 600, glyphset::Base()))
        return false;
    g_fontPx = px, g_smallPx = smallPx, g_fontDev = dev;
    return true;
}

// ---------------------------------------------------------------- drawing
constexpr u32 kHud = 0x82C9F3;  // the HUD's chrome (130, 201, 243)
constexpr u32 kDim = 0x6E8EA8;  // secondary text
constexpr u32 kBack = 0x0D0B1A; // the panel base (13, 11, 26)
static u32 Argb(u32 rgb, float a) { return (static_cast<u32>(Clampf(a, 0, 1) * 255 + 0.5f) << 24) | (rgb & 0xFFFFFF); }

struct Badge
{
    glyphs::Id btn;
    int press;
    bool lit;       // the control it badges is lit: the glyph's chrome goes the game's active yellow
    float x, y, h;  // centre, height
};

// The HUD's controls by name (ui::Collect: visible, enabled, on screen), refreshed every 100 ms.
static std::vector<ui::Item> g_items;
static DWORD g_itemsAt = 0;

static const ui::Item* Item(const char* name, int nth = 0)
{
    int n = 0;
    for (const ui::Item& it : g_items)
        if (strcmp(it.name, name) == 0 && n++ == nth)
            return &it;
    return nullptr;
}

// Size and placement (TASK_GLYPHS_HUD.md 5): a badge is a button's sign as high as every other (core\game\signsize.h; until 23 Dec 2026 0.45 of its
// control's height) - and sits where the HUD's own frames put their tabs: centred on the control, half
// across the frame line of the control's panel that faces the open screen (the top panels' bottom line: the maneuver
// bar, the NeuroNet box, the cruise box; the bottom panels' header top line: the consumables, the weapon groups, the contact
// list's next enemy and expander). Never over a control (until 23 Dec 2026 those two stood inside the band beside theirs, where the
// game has the target's button and the hail), never on a corner, never a fixed pixel size. The frame lines are measured from the controls' rects
// at 4K (research\experience\runs\ui_glyphs_2026-10-25, probe_4k): the maneuver bar's line 0.0088 H under its buttons'
// bottom edge (buttons hh 78 at y 85, the line at ~182), the NeuroNet box's line the same under its buttons (hh 40 at
// y 52, line ~110), the cruise box's bottom line 2 hh under its centre (y 248, hh 39, line ~326), the bottom panels'
// header line 0.025 H above their controls' centres (y 1559 / 1558, line ~1505). HudShift moves the panels whole, so
// the offsets hold in its layouts; the controls themselves come by name from ui::Collect (visible ones only).
static void Badges(std::vector<Badge>& out, float H, int sw, int sh)
{
    const float size = hudsize::SignH(H);
    auto push = [&](glyphs::Id btn, int press, bool lit, float x, float y, float h)
    {
        x = Clampf(x, h * 0.5f, sw - h * 0.5f);
        y = Clampf(y, h * 0.5f, sh - h * 0.5f);
        out.push_back({btn, press, lit, x, y, h});
    };
    enum Anchor
    {
        TopPanel,    // half across the panel's bottom line under the control
        UnderBox,    // half across the cruise box's bottom line
        BottomPanel, // half across the header's top line over the control
    };
    auto on = [&](const char* name, presets::Action a, Anchor an, bool lit = false, int nth = 0)
    {
        glyphs::Id btn;
        int press;
        const ui::Item* it = Item(name, nth);
        if (!it || !Button(a, btn, press))
            return;
        const float h = size;
        switch (an)
        {
        case TopPanel: push(btn, press, lit, it->x, it->y + it->hh + H * 0.0088f, h); break;
        case UnderBox: push(btn, press, lit, it->x, it->y + it->hh * 2, h); break;
        case BottomPanel: push(btn, press, lit, it->x, it->y - H * 0.025f, h); break;
        }
    };
    // the maneuver bar: ManeuverButton0..3 are, left to right, free flight, goto, dock, formation (keymap.ini
    // IDR_SPACE order; the A badge sits on whichever of goto / dock the press would start); lit = the running maneuver
    // (space::Pilot op: FreeFlight 19, Goto 2, Dock 7 / InstantTradeLane 9, Formation 10)
    const int op = ManeuverLit(true, g_ctx.autopilot) ? g_s.maneuverOp : -1;
    on("ManeuverButton0", presets::Action::FreeFlight, TopPanel, op == 19);
    if (g_s.context == contextact::Does::Goto && !g_s.targetLoot)
        on("ManeuverButton1", presets::Action::Context, TopPanel, op == 2);
    else if (g_s.targetValid && g_s.targetDockable)
        on("ManeuverButton2", presets::Action::Context, TopPanel, op == 7 || op == 9);
    on("ManeuverButton3", presets::Action::Formation, TopPanel, op == 10);
    on("ManeuverCruiseButton", presets::Action::Cruise, UnderBox, g_s.cruising || g_s.cruiseCharging);
    on("NNNavmapButtonRoot", presets::Action::Hub, TopPanel);
    // the contact list's header: LB over the expander, R3 over the next-enemy icon
    on("SwitchToContactList", presets::Action::TargetPicker, BottomPanel);
    on("NextEnemyButton", presets::Action::TargetSmart, BottomPanel);
    on("NextEnemyButton", presets::Action::NextEnemy, BottomPanel);
    // the status panel's header: the D-pad over each consumable, Y over the active weapon group (lit)
    on("HudRepairButton", presets::Action::Nanobot, BottomPanel);
    on("UseBatteryButton", presets::Action::Battery, BottomPanel);
    if (uiopt::Get().weaponGroups == 1)
        on("HudWeaponGroupButton", presets::Action::WeaponGroup, BottomPanel, true, std::clamp(g_ctx.weaponGroup - 1, 0, 2));
    // the FLvibed bar button (the HOST track's native button): View held, lit while the autopilot flies
    float cx, cy, hw, hh;
    if (g_host && g_host->UiButtonRect && g_host->UiButtonRect(kUiBtnBar, &cx, &cy, &hw, &hh))
    {
        glyphs::Id btn;
        int press;
        if (Button(presets::Action::Autopilot, btn, press) && (g_ctx.apKnown || g_ctx.autopilot))
            push(btn, press, g_ctx.autopilot, cx, cy + hh + H * 0.0088f, size);
    }
}

// The press's mark: a thin bar in the glyph's chrome under it for a hold, two short ones for a double tap (the legend spells it out beside the
// row: presets::PressMark); none for a tap.
static void PressBars(int press, float cx, float cy, float h, float alpha, u32 rgb = glyphs::kChrome)
{
    const float t = std::max(1.5f, h * 0.06f), y = cy + h * 0.5f + t * 0.6f;
    if (press == 1)
        render::Box(cx - h * 0.28f, y, h * 0.56f, t, Argb(rgb, alpha));
    else if (press == 2)
        render::Box(cx - h * 0.28f, y, h * 0.22f, t, Argb(rgb, alpha)), render::Box(cx + h * 0.06f, y, h * 0.22f, t, Argb(rgb, alpha));
}

static struct
{
    int badges = 0, legendRows = 0, prompts = 0;
    bool status = false;
    float h = 0;
} g_last;

// The legend's first `rows` rows in `b` (its place, taken here)
static void DrawLegend(const Legend& l, int rows, const hudplaces::Box& b, float rowH, float gh, float gap)
{
    const float H = g_last.h, x0 = b.x0;
    float y = b.y0;
    hudplaces::Say(hudplaces::Who::Legend, {b}, flclock::WallMs64());
    render::Gradient(x0 - H * 0.015f, y - H * 0.008f, b.x1 - b.x0 + H * 0.03f + fl::ScreenWidth() * 0.02f, b.y1 - b.y0 + H * 0.016f,
                     Argb(kBack, 0.0f), Argb(kBack, 0.5f), Argb(kBack, 0.5f), Argb(kBack, 0.0f));
    // a thin edge line in the HUD's frame colour along the left, subtle (the panels' line (118, 151, 180))
    render::Box(x0 - H * 0.012f, y - H * 0.004f, std::max(1.0f, H * 0.001f), b.y1 - b.y0 + H * 0.008f,
                Argb(0x7697B4, 0.45f));
    if (l.title)
    {
        render::SetFont(g_small);
        render::Text(x0, y, l.title, Argb(kDim, 0.95f));
        render::SetFont(g_font);
        y += g_small.lineHeight * 1.3f;
    }
    for (int i = 0; i < rows; ++i)
    {
        const Legend::Row& r = l.rows[i];
        const float cy = y + rowH * 0.5f;
        glyphs::Draw(r.btn, x0 + gh * 0.5f, cy, gh, 0.95f);
        PressBars(r.press, x0 + gh * 0.5f, cy, gh, 0.9f);
        float x = x0 + gh + gap;
        render::Text(x, cy - g_font.lineHeight * 0.5f, r.label, Argb(kHud, 0.95f));
        x += static_cast<float>(render::TextWidth(g_font, r.label));
        if (r.count >= 0)
        {
            wchar_t buf[16];
            swprintf_s(buf, L" %d", r.count);
            render::Text(x, cy - g_font.lineHeight * 0.5f, buf, Argb(0xF0F4F8, 0.95f));
            x += static_cast<float>(render::TextWidth(g_font, buf));
        }
        if (r.press)
        {
            render::SetFont(g_small);
            render::Text(x + gap, cy - g_small.lineHeight * 0.5f, presets::PressMark(r.press), Argb(kDim, 0.95f));
            render::SetFont(g_font);
        }
        y += rowH;
    }
    g_last.legendRows = rows;
}

void Render(void* device)
{
    g_last = decltype(g_last)();
    if (!g_enabled || !(g_ctx.active || g_ctx.line) || !device)
        return;
    if (views::HudActive()) // HUD 2 replaces the game's HUD: it has its own prompts, chips and lines (CLASSIC unchanged)
        return;
    const uiopt::UiOptions& o = uiopt::Get();
    render::SetDevice(device);
    glyphs::SetDevice(device);
    int sw = 0, sh = 0;
    if (!render::ScreenSize(sw, sh) || sh < 100)
        return;
    const float H = static_cast<float>(sh), W = static_cast<float>(sw);
    const float ts = o.textSize / 100.0f;
    // the HUD's own label size (fonts.ini HudSmall 0.029 H) for the legend, the status line and the world prompts
    const int px = std::max(10, static_cast<int>(H * 0.029f * ts + 0.5f));
    const int smallPx = std::max(8, static_cast<int>(H * 0.021f * ts + 0.5f));
    if (!Fonts(px, smallPx, device))
        return;
    const DWORD now = flclock::WallMs();
    if (now - g_itemsAt > 100)
    {
        g_items = ui::Collect();
        g_itemsAt = now;
    }
    if (!render::Begin(g_font))
        return;
    g_last.h = H;

    // (a) the badges
    if (o.hudGlyphs && g_ctx.active)
    {
        std::vector<Badge> badges;
        Badges(badges, H, sw, sh);
        for (const Badge& b : badges)
        {
            const u32 rgb = b.lit ? glyphs::kLit : glyphs::kChrome;
            glyphs::Draw(b.btn, b.x, b.y, b.h, 0.95f, rgb);
            PressBars(b.press, b.x, b.y, b.h, 0.95f, rgb);
        }
        g_last.badges = static_cast<int>(badges.size());
        std::vector<hudplaces::Box> stand;
        for (const Badge& b : badges)
            stand.push_back({b.x - b.h * 0.5f, b.y - b.h * 0.5f, b.x + b.h * 0.5f, b.y + b.h * 0.5f});
        hudplaces::Say(hudplaces::Who::Badges, std::move(stand), flclock::WallMs64());
    }

    // (c) the status line under the maneuver bar, right of the cruise box that hangs under the bar's left end
    if (!g_s.status.empty() && g_ctx.flying)
    {
        float barBottom = 0, barLeft = 1e9f, barRight = 0;
        int n = 0;
        for (int i = 0; i < 4; ++i)
        {
            char name[20];
            sprintf_s(name, "ManeuverButton%d", i);
            if (const ui::Item* it = Item(name))
            {
                barBottom = std::max(barBottom, it->y + it->hh);
                barLeft = std::min(barLeft, it->x - it->hw);
                barRight = std::max(barRight, it->x + it->hw);
                ++n;
            }
        }
        if (n)
        {
            float x0 = barLeft;
            if (const ui::Item* cruise = Item("ManeuverCruiseButton"))
                if (cruise->y > barBottom - cruise->hh) // it hangs under the bar: start right of it
                    x0 = std::max(x0, cruise->x + cruise->hw + H * 0.012f);
            const float tw = static_cast<float>(render::TextWidth(g_font, g_s.status));
            // (as near to its place under the bar as nothing stands there: who speaks, an open window)
            const float th = g_font.lineHeight + H * 0.006f, edge = H * 0.01f;
            float x = x0, y = barBottom + H * 0.0148f;
            if (!hudplaces::Free(hudplaces::Ask(hudplaces::Who::Status, W, H), tw, th, x, y, {edge, 0, W - edge, H * 0.4f}, H * 0.002f, x, y))
                x = Clampf(x0, edge, W - tw - edge), y = barBottom + H * 0.01f;
            hudplaces::Say(hudplaces::Who::Status, {{x, y, x + tw, y + th}}, flclock::WallMs64());
            render::Gradient(x - H * 0.01f, y - H * 0.003f, tw + H * 0.02f, g_font.lineHeight + H * 0.006f,
                             Argb(kBack, 0.0f), Argb(kBack, 0.55f), Argb(kBack, 0.55f), Argb(kBack, 0.0f));
            render::Text(x, y, g_s.status, Argb(kHud, 0.95f));
            g_last.status = true;
        }
    }

    // (b) the legend in the empty right-middle (steps aside while a modal has its own prompt bar)
    if (o.buttonLegend == 0 && g_ctx.flying && !g_modal && !g_s.legend.rows.empty())
    {
        // the glyphs a button's sign high, the rows 1.3 of it, the labels in the HUD font
        const Legend& l = g_s.legend;
        const float gh = hudsize::SignH(H), rowH = std::max(gh, static_cast<float>(g_font.lineHeight)) * 1.3f, gap = gh * 0.35f;
        const float right = W - W * 0.02f;
        float maxW = 0;
        for (const Legend::Row& r : l.rows)
        {
            float w = gh + gap + static_cast<float>(render::TextWidth(g_font, r.label));
            if (r.count >= 0)
                w += static_cast<float>(render::TextWidth(g_font, L" 00"));
            if (r.press)
                w += static_cast<float>(render::TextWidth(g_small, std::wstring(L" ") + presets::PressMark(r.press))) + gap;
            maxW = std::max(maxW, w);
        }
        // its place: beside the screen's middle, clear of all that stands there before it (the game's panels, an open window, the goal panel, who
        // speaks, the warnings); where it is too long for the room between them its last rows wait
        const float titleH = l.title ? g_small.lineHeight * 1.3f : 0.0f, rim = H * 0.008f;
        const std::vector<hudplaces::Box> taken = hudplaces::Ask(hudplaces::Who::Legend, W, H);
        int rows = static_cast<int>(l.rows.size());
        const float x0 = right - maxW;
        float y = 0;
        if (hudplaces::FreeRows(taken, rows, rowH, titleH, x0, right, H * 0.5f, H * 0.02f, H * 0.98f, rim, y))
            DrawLegend(l, rows, {x0, y, right, y + titleH + rowH * rows}, rowH, gh, gap);
    }

    // (d) the world prompts: by the target when a dock is possible now, by loot in the tractor's reach
    if (o.worldPrompts == 0 && g_ctx.active && g_ctx.flying && !g_modal && !views::ApSteers())
    {
        auto prompt = [&](const float world[3], presets::Action a, const wchar_t* label)
        {
            glyphs::Id btn;
            int press;
            float s[3];
            if (!Button(a, btn, press) || !fl::WorldToScreen(world, s))
                return;
            if (s[0] < 0 || s[0] > W || s[1] < 0 || s[1] > H)
                return;
            std::wstring text = press ? presets::PressMark(press) + std::wstring(L" {") : L"{";
            for (const char* p = glyphs::Name(btn); *p; ++p)
                text += static_cast<wchar_t>(*p);
            text += L"} ";
            text += label;
            const float tw = glyphs::Text(g_font, 0, 0, text, 0, hudsize::SignH(H), true);
            const float x = Clampf(s[0] - tw * 0.5f, 0.0f, W - tw), y = std::min(s[1] + H * 0.07f, H * 0.8f);
            render::Gradient(x - H * 0.008f, y - H * 0.003f, tw + H * 0.016f, g_font.lineHeight + H * 0.006f,
                             Argb(kBack, 0.45f), Argb(kBack, 0.45f), Argb(kBack, 0.45f), Argb(kBack, 0.45f));
            glyphs::Text(g_font, x, y, text, Argb(kHud, 0.95f), hudsize::SignH(H));
            ++g_last.prompts;
        };
        if (g_s.dockInRange && !g_s.cruising && !g_s.cruiseCharging)
            prompt(g_s.targetPos, presets::Action::Context, L"DOCK");
        if (g_s.lootInReach) // (A tractors the nearest with no target, the targeted loot when it is; X tractors them all)
        {
            const bool viaA = !g_s.targetValid || g_s.targetLootReach;
            const std::wstring label = g_s.lootName.empty() ? std::wstring(L"LOOT") : g_s.lootName + Sep() + g_s.lootDist;
            prompt(g_s.lootPos, viaA ? presets::Action::Context : presets::Action::Tractor, label.c_str());
        }
    }
    render::End(false);
}

void SetModal(bool on) { g_modal = on; }
bool Modal() { return g_modal; }

std::string Command(std::istream& in)
{
    std::string what;
    in >> what;
    if (what == "on" || what == "off")
    {
        g_enabled = what == "on";
        return "padhud " + what;
    }
    std::ostringstream o;
    o << "padhud enabled=" << g_enabled << " active=" << g_ctx.active << " flying=" << g_ctx.flying
      << " modal=" << g_modal << " preset=" << presets::PresetName(g_ctx.preset) << " autopilot=" << g_ctx.autopilot
      << " turret=" << g_ctx.turret << " group=" << g_ctx.weaponGroup << "\n";
    o << "state combat=" << g_s.combat << " target=" << g_s.targetValid << " dockable=" << g_s.targetDockable
      << " dockInRange=" << g_s.dockInRange << " lootInReach=" << g_s.lootInReach << " cruise="
      << (g_s.cruiseCharging ? "charging" : g_s.cruising ? "on" : "off") << " missiles=" << g_s.missiles
      << " nano=" << g_s.nanobots << " batt=" << g_s.batteries << " cm=" << g_s.cms << "\n";
    o << "status='" << text::Utf8(g_s.status) << "'\n";
    o << "legend" << (g_s.legend.title ? std::string(" ") + text::Utf8(g_s.legend.title) : std::string("")) << ":";
    for (const Legend::Row& r : g_s.legend.rows)
    {
        o << " " << glyphs::Name(r.btn) << (r.press == 1 ? "(hold)" : r.press == 2 ? "(twice)" : "") << "=" << text::Utf8(r.label);
        if (r.count >= 0)
            o << " " << r.count;
    }
    o << "\n";
    o << "drawn badges=" << g_last.badges << " legendRows=" << g_last.legendRows << " prompts=" << g_last.prompts
      << " status=" << g_last.status << " H=" << g_last.h << " font=" << g_fontPx << "px\n";
    o << glyphs::Status();
    return o.str();
}

void Shutdown()
{
    render::FreeFont(g_font);
    render::FreeFont(g_small);
    glyphs::Shutdown();
}
} // namespace padhud
