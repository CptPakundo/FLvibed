// HUD 2's new model (h2\h2_model.h) filled from what the game side already reads each frame (plan_050 units 5 and 6):
// HUD 2's model (hud2_impl.h: the target, supplies, prompts, the
// weapon groups' rows), the reticle's facts (core\game\screens\reticle_model.h: the own ship), the threat facts
// (threat_model.h: the contacts), the frame's surface ranges (surfacerange.h, hud2_data.cpp Ranges) and the few reads
// none of them holds (Reads, the caller's). Pure: the game (h2_reads.cpp) and the unit test
// (tests\unit\h2_gamefill_test.cpp) run the same rules.
// Fails closed: a value under its sentinel (-1 / 0 unread), not finite, or an empty word stays UNKNOWN; nothing is read
// back out of a word made for a panel (the attitude word, the joined gun rows, the torpedo row's "HOLD" prefix): such a
// fact comes from Reads or stays unknown. Outside a flight frame (the reticle's facts not flying, or a scene other than
// flight) only the given is written: every fact unknown, never the last flight's values left standing.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2/h2_model.h"
#include "hud2_impl.h"
#include "game/contactlist.h"
#include "game/hudsize.h"
#include "game/hudwake.h"
#include "game/navway.h"
#include "game/surfacerange.h"
#include "ui/glyphs.h"
#include "ui/presets.h"
#include "game/screens/reticle_model.h"
#include "game/screens/threat_model.h"

#include <algorithm>

namespace h2gamefill
{
static_assert(h2::kTrendSec == surfacerange::kTrendSec, "K1's look ahead is the surface range's");
// A launcher as the game's weapon list reads it (space::PlayerWeapons: homing munitions and cruise disruptors).
struct LauncherRead
{
    int kind = h2::kLaunchMissile; // h2::LauncherKind
    int ammo = -1;                 // rounds left, -1 unread
    bool ready = false;            // rounds aboard and its refire run out
    float refire = 0, elapsed = 0; // its refire time and how long since its last shot (s; space::Weapon's)
    std::wstring munition;         // its munition's name (hudinfo::EquipName of its projectile), "" unread
    uint32_t sub = 0;              // its sub-object id (MountRead::sub)
    float health = -1;             // as MountRead::health
    bool homing = false;           // it has a seeker: its missiles home
    bool locked = false;           // its own seeker holds the target (hudinfo::MissileLock of this launcher)
    float reach = 0;               // its seeker's range (m; space::Weapon::seekerRange), 0 unread or no seeker
};
// A mount as the weapon list and the droppers' read name it, by its sub-object id (space::Weapon::subObj): the reticle's
// facts' guns and droppers are joined to it by that id, never by their place (hudinfo::Weapons is in the game's fire-slot
// order, the reticle's in the traverser's)
struct MountRead
{
    uint32_t sub = 0;
    std::wstring name;     // its name (hudinfo::WeaponInfo::name), "" unread
    uint32_t groups = 0;   // its weapon groups, bit g-1 group g (hudinfo::WeaponInfo::groups); 0 in none
    bool launcher = false; // a homing or cruise disruptor launcher (the weapon list's launchers: LauncherRead)
    std::wstring munition; // its munition's name, "" unread
    float health = -1;     // its equipment's health, 0..1 (space::Weapon::health, CEquip::GetRelativeHealth); -1 unread
    float refire = 0, elapsed = 0; // as LauncherRead's
};
// a weapon's refire time and how long since its last shot (the game fires again once as much has gone by: CELauncher refireDelayElapsed)
template <class Weapon> void Refire(Weapon& h, float refire, float elapsed)
{
    if (std::isfinite(refire) && std::isfinite(elapsed) && refire >= 0)
        h.refire.Set(refire), h.since.Set(std::max(0.0f, elapsed));
}
struct Name
{
    uint32_t id = 0;
    std::wstring name;
    bool attKnown = false; // its attitude was read this frame (the target card's band: its name's colour, h2_model.h NameRgb)
    int att = h2::kNeutral;
};
struct Listed // a row of the contact list's filter (Reads::listed)
{
    uint32_t id = 0;
    std::wstring name;
    bool attKnown = false; // its attitude was read (space::AttitudeToPlayer)
    int att = h2::kNeutral;
    std::wstring foe{};    // an ally's: whom he fights, "" none now or unread
    float range = -1;      // one in our weapons' range: m to its surface; -1: the frame's ranges say it
};
struct RowRead // what a row of the target list shows of its contact besides the threat facts (hud2_data.h BarsOf, its type bits)
{
    uint32_t id = 0;
    int kind = -1;                // h2::ThingKind, -1 unread
    uint32_t arch = 0;            // its archetype's id, 0 none or unread
    uint32_t shieldGen = 0;       // its mounted shield generator's, 0 none or unread (space::ShieldGeneratorOf)
    bool bars = false;            // it has bars at all
    float shield = -1, hull = -1; // 0..1, -1 unread
    bool fitted = true;           // false: no shield on it
};
// What the caller reads besides the models (each with its own "read" flag or sentinel: unread stays unknown).
struct Reads
{
    int scene = h2::kSceneNone; // h2::Scene, from the game's mode
    bool bars = false;          // only the marked rows stand: the game's letterbox is up, or the HUD is hidden (in flight: h2::Given::bars)
    int W = 0, H = 0;           // the screen (px)
    int view = h2::kViewChase;  // h2::View
    int motion = 0;             // skin_motion: 0 full, 1 fades only, 2 none
    float flashes = 1;          // Hit effects (h2::Given::flashes): 1 Full, 0.5 Soft, 0 Off
    float glow = 1;             // hud_glow (h2::Given::glow): 0 none, 1 the one balance, more above
    bool flow = false;          // pattern_flow (h2::Given::flow)
    int dark = 0, colours = 0;  // dark_mode (h2::Given::dark) and color_blind (h2_sight.h SightSet)
    int wake = h2::kWakeAll;    // the parts awake this frame (hud2_frame.cpp's one hudwake step: hud_fade; all with it off)
    int numbers = 0;            // hud_numbers: 0 when low or just hit, 1 always, 2 never
    int hudPreset = 0;          // hud_size's preset in force (core\game\hudsize.h g_preset: Small, Normal, Large); 0 unread: Normal
    // the flight HUD's frame alone (else as here): hud_opacity 0..1, how far it is in (hud_transition's clock: FrameState::t), hud_parts'
    // two masks (ui\hudparts.h), hud_prompts (0 always, 1 on a change or an action) with whether the player acted since the last fill, group_cue, FLUF's
    // windows over it (shares of the screen)
    float opacity = 1, fade = 1;
    int partsOff = 0, partsClosed = 0, partsSecond = 0;
    int promptShow = 0;
    bool acted = false, groupCue = true, energyBand = false, commHologram = false; // (the last two: the settings of those names)
    bool targetRings = false; // target_rings (h2::Given::targetRings)
    std::vector<h2::OverWindow> over;
    double t = 0;               // the frame's clock (s)
    // the game's own speed unit, its text 1760 (" m/s" on HD Edition 0.7.1; the fact: docs\game\hud.md "The interface's
    // text", the speed unit) without its blanks (the leading space is the game's join with a number); "" unread:
    // unknown
    std::wstring speedUnit;
    float pace = -1, turn = -1, slide = -1; // how it flies (hud2_data.h Flying), -1 unread
    bool targetAttKnown = false; // the target's attitude was read (its answer, space::AttitudeToPlayer)
    int targetAtt = h2::kNeutral;
    int targetApBy = 0; // our autopilot's fight is on the target: 1 the player's order, 2 its own choice, 0 not (h2::Target::apFocus)
    bool targetSpeaks = false; // it speaks on the comm now (h2::Target::speaks)
    int targetShape = -1;                            // h2::ShapeKind (space::ShapeOf); -1 none of them, or unread
    uint32_t targetArch = 0;                          // its archetype's id, 0 unread
    float targetEye[3] = {NAN, NAN, NAN};             // Target::eyeYaw, eyePitch, eyeRoll
    std::vector<std::pair<std::wstring, float>> targetHurt; // its parts that are not whole, by their names: 0..1
    struct Mounted // h2::TargetMount
    {
        uint32_t arch = 0, place = 0;
        float health = 1;
        bool armed = false;
        uint16_t id = 0; // its sub-object id (space::ObjectShape::Mounted::id): what targetSub names
    };
    std::vector<Mounted> targetMounts;
    // TARGETINFO's facts (h2::Target::sub, subName, scanned, cargo, count, pic). The part the player chose on it: the player's
    // ship's subtarget (IObjInspect::get_subtarget), read; 0 none chosen. Its name as the game names it (a group by its type, equipment
    // by its ids_name). Its place among the parts the game's keys step (space::SubtargetParts), of how many, its health: placed
    // (read, and it is one of them)
    bool targetSubRead = false, targetSubPlaced = false;
    uint16_t targetSub = 0;
    std::wstring targetSubName;
    int targetSubAt = 0, targetSubCount = 0;
    float targetSubHealth = 1;
    // the player's last scan of it (core\game\cargoscan.h, the game's own scan): read (the pass-through stands), of this target
    bool targetScanRead = false, targetScanned = false;
    struct Good // h2::TargetCargo
    {
        std::wstring name;
        int count = 1, pic = 0; // (pic: h2_pics.h Item, 0 none)
    };
    std::vector<Good> targetCargo;
    // its contact read (space::Contact of it): loot or not; loot: how many (CLoot::get_units), its good's picture (0 none)
    bool targetLootRead = false, targetLoot = false;
    int targetLootUnits = 0, targetLootPic = 0;
    // what steps the chosen part back and on: the keyboard's keys of USER_PREV_SUBTARGET / USER_NEXT_SUBTARGET (the keymap, as the
    // player bound them; "" none); read only flying with the keyboard (a pad's chord is the maintainer's to say, OW 2099)
    bool subKeysRead = false;
    std::wstring subPrevKey, subNextKey;
    struct PartPress // ... the pad's, by its layout: the part before, the next, the whole ship; glyph -1: no button
    {
        int glyph = -1, with = -1; // (with: the button held with it, -1 none)
        bool hold = false;
    } subPad[3];
    bool subPadRead = false;
    // the two waypoints' (Model wMarks) distance from the player's ship (m, -1 unread: indicators::ReadWay's world point,
    // fl::PlayerKinematics), their object's attitude (h2::Attitude, -1 unread or a point in space) and whether it speaks now
    float wayRange[2] = {-1, -1};
    bool waySpeaks[2] = {};
    int wayAtt[2] = {-1, -1};
    int wayObj[2] = {-1, -1}; // their object's kind (h2::WayObj, by its contact's type bits), -1 unread
    // the travel marks' other reads (only while that part stands, h2game::Stands): loot in reach and other players'
    // ships, each on the screen (x, y px) or off it (ang, the target's convention); the navigation line toward the first
    // waypoint
    struct WayRead
    {
        int kind = 0; // h2::WayKind
        uint32_t id = 0;
        float range = -1, x = 0, y = 0, ang = 0;
        bool onScreen = false, angOk = false;
        int att = -1;
        bool speaks = false;
        std::wstring name; // another player's
        int mate = -1;     // another player's ship in the player's group: 1 yes, 0 no, -1 not read (h2::Way::mate)
    };
    std::vector<WayRead> moreWays;
    struct SpotRead // an object in view (h2::SeenMark; px)
    {
        uint32_t id = 0;
        int kind = 0, att = -1;
        float range = -1, x = 0, y = 0, r = 0;
        bool hot = false, speaks = false, watched = false, player = false;
        std::wstring name;
    };
    std::vector<SpotRead> spots;
    struct NavRead // (filled by h2_navread.h)
    {
        navway::Seen now;                       // the line
        int to = 0;                             // the place it runs to: 0 the player's waypoint, 1 the objective's (indicators::WayRec)
        float light = 1;                        // the share of its light it is drawn at (navway::Track::light)
        float fx = 0, fy = 0, cx = 0, cy = 0;   // the camera: px a unit at depth 1 (y up), the view's middle (px)
        float pace = 0, turn = 0;               // the ship's speed over its cruise speed, its turn rate over its top one
    };
    NavRead nav;
    // the game's own colours, 0xRRGGBB (exe HudColour*: hostile, friendly, neutral, waypoint, group), -1 unread
    long long gameCol[5] = {-1, -1, -1, -1, -1};
    // the side this frame's hits came from (degrees in the own ship's frame, by band: 0 shield, 1 hull), NaN unread
    float hitYaw[2] = {NAN, NAN}, hitPitch[2] = {NAN, NAN};
    float ourReach = 0;          // OUR guns' reach (m), 0 unread
    bool launchersRead = false;  // the weapon list was read (else the launchers are unknown)
    std::vector<LauncherRead> launchers;
    std::vector<MountRead> mounts; // the mounts' names, groups and munitions (empty: unread - the guns' names and groups unknown)
    std::vector<Name> names;     // the listed ships' names as the game names them, by id
    // the contact list's filter (the header's, OW 1289): picked, its rows as the old list fills them (hud2_click.cpp FillList:
    // the filter's kind, in the game's order, at most 10), each with its attitude asked; not picked: the threats' rows only
    bool listOn = false;
    int listFilter = -1; // the filter picked (h2::ListFilter, kFilterNone none); -1: not read (Model::filter none)
    std::vector<Listed> listed;
    std::vector<Listed> allies; // who fights the player's foes, in the foot's order (h2\h2_allies.h), with whom each fights
    bool awake = false;         // the list woke in calm (h2\h2_wake.h) ...
    std::vector<Listed> near;   // ... and what is in our weapons' range, the nearest first, each with its range
    std::vector<uint32_t> order; // the object ids of the game's own contact list, from its top (core\game\contactlist.h Rows)
    std::vector<RowRead> rows; // of every contact a row may be of, by its id
    // the D-pad's directions (up, right, down, left) as the bindings give them: the action each one's press does
    // (presets::Action, 0 nothing) and its word (presets::ActionWord); unread: unknown
    bool dpadRead = false;
    int dpad[4] = {};
    std::wstring dpadWord[4];
    int family = -1; // the pad family the buttons are shown in (glyphs::Current(), h2::PadFamily); -1 unread
    // the middle of the screen (plan_050 unit 8): the cursor (the game's mouse, which the pad moves too: px), the lead
    // points of this frame (core\game\aimlead.h: in cruise, on a lane, docked unread) and the aim snap
    bool cursorRead = false;
    float cursorX = 0, cursorY = 0;
    int mouseFlightOn = -1; // the player's mouse flight on (h2::Input::mouseFlightOn, fl.h MouseFlightOn): 1 on, 0 off, -1 unread
    bool leadsRead = false;
    struct LeadRead
    {
        uint32_t id = 0;
        bool target = false;
        int cls = 0; // aimlead::Cls (kOther, kShip, kAsteroid): h2::LeadClass's order
        float sx = 0, sy = 0;
    };
    std::vector<LeadRead> leads;
    bool snapRead = false, snapped = false;
    // the own ship's box on the screen (px: x0, y0, x1, y1), third person only (h2_reads.cpp: its physical sphere through the camera)
    bool shipRead = false;
    float shipBox[4] = {};
    bool eyeRead = false; // ... and how the camera sees it (h2_sphere.h Eye: its yaw, pitch and roll, degrees)
    float eye[3] = {};
    uint32_t tailShip = 0; // the ship on the player's tail (hud2_impl.h TailShip), 0 none found
    int travel = -1;       // on a trade lane or in a jump (space::ReadPilot: lane, jumping), -1 unread
    int scanned = -1;      // a patrol scans the player or waits for an answer (patrolscan.h), -1 unread
    int field = -1, ahead = -1, thrown = -1, reached = -1; // h2::Situation's (h2_reads.cpp PerilsRead), -1 unread
};
static_assert(h2::kWakeArch == (hudwake::Ring | hudwake::Ship) && h2::kWakeArms == static_cast<int>(hudwake::Loadout) &&
                  h2::kWakeTarget == static_cast<int>(hudwake::Target) && h2::kWakeNav == static_cast<int>(hudwake::Nav) &&
                  h2::kWakeAll == static_cast<int>(hudwake::All),
              "h2::WakeBit numbers hudwake::Elem");
static_assert(h2::kPadXbox ==static_cast<int>(glyphs::Family::Xbox) && h2::kPadPlayStation == static_cast<int>(glyphs::Family::PlayStation) &&
                  h2::kPadNintendo == static_cast<int>(glyphs::Family::Nintendo) && h2::kPadSteam == static_cast<int>(glyphs::Family::Steam),
              "h2::PadFamily numbers glyphs::Family");
static_assert(h2::kActNanobot == static_cast<int>(presets::Action::Nanobot) && h2::kActBattery == static_cast<int>(presets::Action::Battery) &&
                  h2::kActCm == static_cast<int>(presets::Action::Cm) && h2::kActMine == static_cast<int>(presets::Action::Mine),
              "h2::PadAction numbers presets::Action's supplies");

// hud_size's preset (hudsize::Preset) as HUD 2's given.hudSize (h2_model.h: 0 small, 1 normal, 2 large; the steps
// h2_elements.h SizeSteps): the two orders are the same, offset by Automatic; anything else (unread, Automatic) Normal
static_assert(hudsize::Normal - hudsize::Small == 1 && hudsize::Large - hudsize::Small == 2, "hud_size's presets in given.hudSize's order");
inline int HudSizeOf(int preset) { return preset >= hudsize::Small && preset <= hudsize::Large ? preset - hudsize::Small : 1; }

inline bool Fin(float v) { return std::isfinite(v); }
inline void Share(h2::Fact<float>& f, float v) // a 0..1 share whose sentinel is < 0
{
    if (Fin(v) && v >= 0)
        f.Set(v > 1 ? 1.0f : v);
}
inline void Word(h2::Fact<std::wstring>& f, const std::wstring& w)
{
    if (!w.empty())
        f.Set(w);
}
// A prompt with neither a glyph nor a key was not filled (or its key travels elsewhere, e.g. the torpedo row's text):
// all three facts stay unknown, never "none".
inline void Bind(h2::Binding& b, const hud2::Prompt& p)
{
    const bool glyph = p.btn != glyphs::COUNT;
    if (!glyph && p.key.empty())
        return;
    if (glyph)
        b.glyph.Set(static_cast<int>(p.btn));
    else
        b.glyph.SetNone();
    if (p.key.empty())
        b.key.SetNone();
    else
        b.key.Set(p.key);
    b.hold.Set(p.hold);
}

// The engine's state by the game's own flags, the strongest first: a disruption's wait, the cruise (charging, then at
// speed), the afterburner, the killed engine, the reverse throttle.
inline int EngineOf(const reticlemodel::Model& r)
{
    if (Fin(r.cruiseWait) && r.cruiseWait > 0)
        return h2::kEngDisrupted;
    if (r.cruise == 2)
        return h2::kEngCruise;
    if (r.cruise == 1)
        return h2::kEngCruiseCharge;
    if (r.burner)
        return h2::kEngBurner;
    if (r.kill)
        return h2::kEngKill;
    if (r.reverse)
        return h2::kEngReverse;
    return h2::kEngNormal;
}

// the navigation line (Reads::nav); the camera or a point of it unread: none of it
inline void FillNav(const Reads& x, h2::Travel& out)
{
    const Reads::NavRead& n = x.nav;
    if (n.now.at.size() < 2 || !(n.fx > 0) || !(n.fy > 0) || !Fin(n.fx) || !Fin(n.fy) || !Fin(n.cx) || !Fin(n.cy))
        return;
    auto line = [](const navway::Seen& s, h2::NavLine& to) {
        for (const navway::Seen::P& p : s.at)
        {
            if (!Fin(p.at[0]) || !Fin(p.at[1]) || !Fin(p.at[2]) || !Fin(p.right[0]) || !Fin(p.right[1]) || !Fin(p.right[2]))
                return to = h2::NavLine(), void();
            h2::NavPoint q;
            q.x.Set(p.at[0]), q.y.Set(p.at[1]), q.z.Set(p.at[2]), q.rx.Set(p.right[0]), q.ry.Set(p.right[1]), q.rz.Set(p.right[2]);
            if (Fin(p.bend))
                q.bend.Set(p.bend);
            to.points.push_back(q);
        }
        for (const std::pair<float, float>& g : s.hidden)
        {
            h2::NavHide q;
            q.from.Set(g.first), q.to.Set(g.second);
            to.hides.push_back(q);
        }
        if (s.rail >= 0)
            to.rail.Set(s.rail);
        else
            to.rail.SetNone();
        if (s.now > 0)
            to.past.Set(s.now);
        else
            to.past.SetNone();
    };
    line(n.now, out.line);
    if (Fin(n.light))
        out.line.light.Set(n.light);
    h2::NavView& v = out.view;
    v.fx.Set(n.fx / x.W), v.fy.Set(n.fy / x.H), v.cx.Set(n.cx / x.W), v.cy.Set(n.cy / x.H);
    v.pace.Set(n.pace), v.turn.Set(n.turn);
}
// The frame into `out` (a fresh model first). `carry`: the contacts' arrival numbers (the adapters' shared helper).
inline void Fill(const hud2::Model& m, const reticlemodel::Model& r, const threatmodel::Model& thr,
                 const std::vector<surfacerange::Range>& ranges, const Reads& x, h2::Arrivals& carry, h2::Model& out)
{
    out = h2::Model();
    h2::Given& g = out.given;
    g.scene = x.scene, g.W = x.W, g.H = x.H, g.view = x.view, g.motion = x.motion, g.flashes = x.flashes >= 0 && x.flashes <= 1 ? x.flashes : 1.0f, g.t = std::isfinite(x.t) ? x.t : 0;
    g.glow = x.glow >= 0 && x.glow <= h2::kGlowMost ? x.glow : 1.0f;
    g.flow = x.flow;
    g.dark = x.dark > 0 ? h2::kDarkOn : h2::kDarkOff, out.travel.colours.set = x.colours > 0 && x.colours < h2::kSights ? x.colours : 0;
    g.numbers = x.numbers, g.hudSize = HudSizeOf(x.hudPreset), g.wake = x.wake & h2::kWakeAll;
    if (x.scene == h2::kSceneFlight)
        g.opacity = std::min(1.0f, std::max(0.0f, x.opacity)), g.fade = std::min(1.0f, std::max(0.0f, x.fade)), g.partsOff = x.partsOff, g.partsClosed = x.partsClosed, g.partsSecond = x.partsSecond,g.over = x.over,
        g.promptShow = x.promptShow, g.acted = x.acted, g.groupCue = x.groupCue, g.energyBand = x.energyBand, g.commHologram = x.commHologram,
        g.targetRings = x.targetRings;
    g.bars = x.scene == h2::kSceneFlight && x.bars; // (the given alone: the rows that stand then are filled by h2_reads.cpp CoreFrame)
    if (g.bars || x.scene != h2::kSceneFlight || !r.flying)
        return;

    // ---- the own ship (the reticle's facts)
    h2::Own& o = out.own;
    Share(o.hull, r.hull);
    Share(o.shield, r.shield);
    if (o.shield.Has())
        o.shieldState.Set(r.shieldUp ? h2::kShieldUp : h2::kShieldRebuilding);
    if (Fin(r.hullMax) && r.hullMax > 0)
        o.hullMax.Set(r.hullMax);
    if (Fin(r.shieldMax) && r.shieldMax > 0)
        o.shieldMax.Set(r.shieldMax);
    if (Fin(r.speed) && r.speed >= 0)
        o.speed.Set(r.speed);
    for (const auto& [fact, v] : {std::pair<h2::Fact<float>*, float>{&o.pace, x.pace}, {&o.turn, x.turn}, {&o.slide, x.slide}})
        if (Fin(v) && v >= 0)
            fact->Set(v);
    Word(o.speedUnit, x.speedUnit);
    if (Fin(r.throttle))
        o.throttle.Set(r.throttle < -1 ? -1.0f : r.throttle > 1 ? 1.0f : r.throttle);
    o.engine.Set(EngineOf(r));
    Share(o.boost, r.boost);
    if (Fin(r.charge))
        o.cruiseCharge.Set(r.cruise == 0 ? 0.0f : r.cruise == 2 ? 1.0f : std::min(1.0f, std::max(0.0f, r.charge)));
    if (r.cruise == 1 && Fin(r.chargeLeft) && r.chargeLeft >= 0)
        o.cruiseSeconds.Set(r.chargeLeft);
    else if (r.cruise == 0 && !(Fin(r.cruiseWait) && r.cruiseWait > 0))
        o.cruiseSeconds.SetNone(); // (a disruption's wait is a share, not seconds: unknown then)
    Share(o.power, r.power);
    if (r.key.ship)
        o.shipKey.Set(r.key.ship);
    if (r.key.shield)
        o.shieldKey.Set(r.key.shield);
    if (r.key.engine)
        o.engineKey.Set(r.key.engine);
    if (r.key.thruster)
        o.thrusterKey.Set(r.key.thruster);
    if (r.batteries >= 0)
        o.batteries.Set(r.batteries);
    if (r.nanobots >= 0)
        o.nanobots.Set(r.nanobots);

    // ---- the target (HUD 2's model; its attitude from the caller's read, never from the card's word)
    h2::Target& t = out.target;
    if (!m.target || !m.targetId)
        t.id.SetNone();
    else
    {
        t.id.Set(m.targetId);
        Word(t.name, m.tName);
        Word(t.cls, m.tClass);
        Word(t.faction, m.tFaction);
        t.waypoint.Set(m.tWaypoint); // (the one derivation: hud2_data.cpp ProjectWaypoints)
        t.apFocus.Set(x.targetApBy);
        t.speaks.Set(x.targetSpeaks);
        if (x.targetAttKnown)
            t.attitude.Set(x.targetAtt);
        if (m.tLevel >= 0)
            t.level.Set(m.tLevel);
        if (m.tBars) // (no bars is the card's own rule, not a read: unknown then)
            Share(t.shield, m.tShield), Share(t.hull, m.tHull);
        if (const surfacerange::Range* g2 = surfacerange::Find(ranges, m.targetId))
        {
            if (g2->ok && Fin(g2->surface))
                t.range.Set(g2->surface);
            if (g2->closingOk && Fin(g2->closing))
                t.closing.Set(g2->closing);
        }
        for (const threatmodel::Threat& th : thr.threats)
            if (th.id == m.targetId && th.ship && Fin(th.reach) && th.reach > 0)
                t.reach.Set(th.reach);
        if (x.targetShape >= 0)
        {
            t.shape.Set(x.targetShape);
            if (x.targetArch)
                t.arch.Set(x.targetArch);
            if (Fin(x.targetEye[0]) && Fin(x.targetEye[1]) && Fin(x.targetEye[2]))
                t.eyeYaw.Set(x.targetEye[0]), t.eyePitch.Set(x.targetEye[1]), t.eyeRoll.Set(x.targetEye[2]);
            for (const auto& [name, health] : x.targetHurt)
            {
                h2::TargetPart p;
                p.name.Set(name), p.health.Set(health);
                t.parts.push_back(p);
            }
            t.mounts.reserve(x.targetMounts.size());
            for (const Reads::Mounted& q : x.targetMounts)
            {
                h2::TargetMount p;
                p.arch.Set(q.arch), p.place.Set(q.place), p.health.Set(q.health), p.armed.Set(q.armed);
                t.mounts.push_back(p);
            }
            // (the chosen part: its place among the mounts; one of its collision groups - a wing - or a part shot off is none
            // of them: unknown then)
            if (x.targetSubRead && !x.targetSub)
                t.sub.SetNone();
            else if (x.targetSubRead)
                for (size_t i = 0; i < x.targetMounts.size(); ++i)
                    if (x.targetMounts[i].id == x.targetSub)
                    {
                        t.sub.Set(static_cast<int>(i));
                        break;
                    }
        }
        else
            t.shape.SetNone();
        // (the chosen part among those the game's keys step, its name and health: a wing too)
        if (x.targetSubRead && !x.targetSub)
            t.subName.SetNone(), t.subAt.SetNone(), t.subCount.SetNone(), t.subHealth.SetNone();
        else if (x.targetSubPlaced)
        {
            Word(t.subName, x.targetSubName);
            t.subAt.Set(x.targetSubAt), t.subCount.Set(x.targetSubCount), t.subHealth.Set(x.targetSubHealth);
        }
        if (x.targetScanRead) // (no scan of it: none, an empty hold its one line - h2_panels_card.cpp)
        {
            t.scanned.Set(x.targetScanned);
            for (const Reads::Good& good : x.targetCargo) // (empty without a scan of it: h2_reads.cpp)
            {
                if (good.name.empty()) // (a part of the ship's the game itself has no name for)
                    continue;
                // (the same thing on more than one mount is one line, counted: four turrets of one kind)
                if (const auto same = std::find_if(t.cargo.begin(), t.cargo.end(), [&](const h2::TargetCargo& o) { return o.name.Has() && o.name.v == good.name; }); same != t.cargo.end())
                {
                    same->count.Set(same->count.v + good.count);
                    continue;
                }
                h2::TargetCargo c;
                Word(c.name, good.name);
                c.count.Set(good.count);
                if (good.pic)
                    c.pic.Set(good.pic);
                else
                    c.pic.SetNone();
                t.cargo.push_back(c);
            }
        }
        if (x.targetLootRead && !x.targetLoot)
            t.count.SetNone(), t.pic.SetNone();
        else if (x.targetLootRead)
        {
            t.count.Set(x.targetLootUnits);
            if (x.targetLootPic)
                t.pic.Set(x.targetLootPic);
            else
                t.pic.SetNone();
        }
        for (const RowRead& q : x.rows) // (what its bars wear, with the wire view or without: h2\h2_barlook.h)
            if (q.id == m.targetId && q.kind >= 0)
            {
                if (q.arch)
                    t.hullKey.Set(q.arch);
                if (q.shieldGen)
                    t.shieldKey.Set(q.shieldGen);
            }
    }

    // ---- the contacts, each once: the threat facts' ships and the stations that did something against the player (no row in
    // the list: Contact::solar; what the threat sphere draws, missiles too: h2_threatsfill.h), always (the situation rule's
    // fight is read from them, h2_situation.h); a filter picked (the header's, OW 1289): its other rows after them
    // (Reads::listed; so a narrow filter still lists the enemies). Then the held target's row, always (OW 896 "Always show it"), when no row holds it. A row with no threat facts has no
    // deed against the player (the threat model lists every ship with one): not firing, not hitting, no missile, and no
    // arrival number. Where they stand in the list: Contact::place, below.
    auto holds = [&](uint32_t id) {
        for (const h2::Contact& c : out.contacts)
            if (c.id.v == id)
                return true;
        return false;
    };
    auto threatOf = [&](uint32_t id) -> const threatmodel::Threat* {
        for (const threatmodel::Threat& th : thr.threats)
            if (th.id == id && th.ship && !th.missile)
                return &th;
        return nullptr;
    };
    // (a row at the end of `to`: the contacts, the allies, the list awake)
    auto row = [&](std::vector<h2::Contact>& to, uint32_t id, const std::wstring& name, const threatmodel::Threat* th, bool attKnown, int att) -> h2::Contact& {
        h2::Contact c;
        c.id.Set(id);
        Word(c.name, name);
        if (const surfacerange::Range* g2 = surfacerange::Find(ranges, id))
        {
            if (g2->ok && Fin(g2->surface))
                c.range.Set(g2->surface);
            if (g2->closingOk && Fin(g2->closing))
                c.closing.Set(g2->closing);
        }
        if (attKnown)
            c.attitude.Set(att);
        if (!th)
            c.firing.Set(false), c.hitting.Set(false), c.missiles.Set(0), c.solar.SetNone(), c.shotAge.SetNone();
        else
        {
            c.solar.Set(!th->ship);
            if (!th->ship && !c.range.Has()) // (the surface ranges are the ships')
                c.range.Set(std::max(0.0f, th->dist - th->radius));
            if (th->hostile) // (else listed by a deed: its attitude the caller's read, Name::att; none read: unknown)
                c.attitude.Set(h2::kHostile);
            c.firing.Set(th->firingAt || th->rounds > 0 || th->nearMisses > 0);
            c.hitting.Set(th->hits > 0 || th->hitShield > 0 || th->hitHull > 0); // (this frame; the hold is the renderer's)
            th->sinceShot >= 0 && Fin(th->sinceShot) ? c.shotAge.Set(th->sinceShot) : c.shotAge.SetNone();
            {
                float loss = 0; // (each band's fall this frame, by the damage this one did to it)
                for (int i = 0; i < r.nHits && i < 2; ++i)
                {
                    const bool hull = r.hits[i].band != 0;
                    float all = 0;
                    for (const threatmodel::Threat& o : thr.threats)
                        all += std::max(0.0f, hull ? o.hitHull : o.hitShield);
                    if (all > 0 && Fin(r.hits[i].loss))
                        loss += std::max(0.0f, r.hits[i].loss) * std::max(0.0f, hull ? th->hitHull : th->hitShield) / all;
                }
                c.loss.Set(loss);
            }
            c.missiles.Set(th->missiles);
            c.arrival.Set(carry.Of(id, g.t));
        }
        for (const RowRead& q : x.rows) // (its meters and its icon)
            if (q.id == id && q.kind >= 0)
            {
                c.kind.Set(q.kind);
                q.arch ? c.arch.Set(q.arch) : c.arch.SetNone();
                if (q.shieldGen)
                    c.shieldKey.Set(q.shieldGen);
                if (!q.bars)
                    c.shield.SetNone(), c.hull.SetNone();
                else
                    Share(c.hull, q.hull), q.fitted ? Share(c.shield, q.shield) : c.shield.SetNone();
            }
        to.push_back(c);
        return to.back();
    };
    for (const threatmodel::Threat& th : thr.threats) // (in both: the situation rule reads its fight from these)
    {
        if (th.missile || !th.id || holds(th.id) || (!th.ship && !th.deed)) // (a station that did nothing is no contact)
            continue;
        std::wstring name;
        bool attKnown = false;
        int att = h2::kNeutral;
        for (const Name& n : x.names)
            if (n.id == th.id)
                name = n.name, attKnown = n.attKnown, att = n.att;
        row(out.contacts, th.id, name, &th, attKnown, att);
    }
    if (x.listOn)
        for (const Listed& l : x.listed)
            if (l.id && !holds(l.id))
                row(out.contacts, l.id, l.name, nullptr, l.attKnown, l.att);
    if (m.target && m.targetId && !holds(m.targetId))
        row(out.contacts, m.targetId, m.tName, threatOf(m.targetId), x.targetAttKnown, x.targetAtt);
    // the allies at the list's foot, and what the list shows awake in calm: rows of their own, made as every contact's (no threat's facts)
    const auto apart = [&](const std::vector<Listed>& from, std::vector<h2::Contact>& to) {
        to.clear();
        for (const Listed& l : from)
        {
            h2::Contact& c = row(to, l.id, l.name, nullptr, l.attKnown, l.att);
            l.foe.empty() ? c.foe.SetNone() : c.foe.Set(l.foe);
            if (Fin(l.range) && l.range >= 0)
                c.range.Set(l.range);
        }
    };
    apart(x.allies, out.allies), apart(x.near, out.awake.rows);
    out.awake.on.Set(x.awake && !x.near.empty());
    for (std::vector<h2::Contact>* of : {&out.contacts, &out.awake.rows}) // (the allies' foot has its own order: h2\h2_allies.h)
    {
        std::vector<std::pair<uint64_t, h2::Contact*>> at;
        for (h2::Contact& c : *of) // (the awake rows the game's list lacks keep their own steady order: h2\h2_wake.h WakeOrder)
        {
            const uint32_t after = of == &out.contacts ? c.id.v : static_cast<uint32_t>(at.size());
            at.push_back({contactlist::Place(x.order, c.id.v, after), &c});
        }
        std::sort(at.begin(), at.end());
        for (size_t i = 0; i < at.size(); ++i)
            at[i].second->place.Set(static_cast<int>(i));
    }
    if (m.enemies >= 0)
        out.hostiles.Set(m.enemies);
    if (x.listFilter >= 0 && x.listFilter <= h2::kFilterNone)
        out.filter.Set(x.listFilter);
    else
        out.filter.SetNone();

    // ---- weapons: the guns as their timers say, named and grouped by the weapon list's read of the same mount (its sub-object
    // id: MountRead; a gun in several groups shows the active one, else its lowest; no groups in play: none), the launchers
    // as the weapon list reads them, the droppers as the reticle's facts count them (their munitions by their mount)
    h2::Weapons& w = out.weapons;
    if (m.realGroups && m.activeGroup >= 0 && m.activeGroup < 3)
        w.active.Set(m.groupNum[m.activeGroup]);
    else if (!m.realGroups)
        w.active.SetNone();
    auto mountOf = [&](int sub) -> const MountRead* {
        for (const MountRead& mr : x.mounts)
            if (static_cast<int>(mr.sub) == sub)
                return &mr;
        return nullptr;
    };
    if (r.mountsRead)
        for (int i = 0; i < r.nGuns && i < reticlemodel::kMaxGuns; ++i)
        {
            const MountRead* mr = mountOf(r.guns[i].sub);
            if (mr && mr->launcher)
                continue; // (a launcher that draws weapon energy: its row is the weapon list's, below)
            if (!mr && !x.mounts.empty())
                continue; // (destroyed: the weapon list drops it a frame before the reticle's read does - ships_equipment.md)
            h2::Gun gun;
            gun.ready.Set(r.guns[i].active && !r.guns[i].firing);
            gun.firing.Set(r.guns[i].firing);
            gun.sub.Set(r.guns[i].sub), gun.on.Set(r.guns[i].active);
            if (r.guns[i].arch) // (its shot's colour and what it draws: the energy meter's pulses, h2_pattern.h ShotLook)
                gun.key.Set(r.guns[i].arch);
            if (Fin(r.guns[i].draw) && r.guns[i].draw >= 0)
                gun.draw.Set(r.guns[i].draw);
            // (its own equipment's health, read by its mount (the caller's: MountRead::health); not found or not read: unknown -
            // counted whole)
            if (mr && Fin(mr->health) && mr->health >= 0)
                gun.health.Set(std::min(1.0f, mr->health));
            if (mr)
            {
                Word(gun.name, mr->name), Refire(gun, mr->refire, mr->elapsed);
                if (!m.realGroups)
                    gun.group.SetNone();
                else if (w.active.Has() && w.active.v >= 1 && w.active.v <= 32 && (mr->groups & (1u << (w.active.v - 1))))
                    gun.group.Set(w.active.v);
                else if (mr->groups)
                {
                    int bit = 0;
                    while (!(mr->groups & (1u << bit)))
                        ++bit;
                    gun.group.Set(bit + 1);
                }
                else
                    gun.group.SetNone();
            }
            w.guns.push_back(gun);
        }
    if (x.launchersRead)
        for (const LauncherRead& l : x.launchers)
        {
            h2::Launcher h;
            h.kind.Set(l.kind);
            Word(h.munition, l.munition);
            if (l.ammo >= 0)
                h.rounds.Set(l.ammo);
            h.ready.Set(l.ready);
            Refire(h, l.refire, l.elapsed);
            if (h.refire.Has()) // (the middle's symbols refill by what the panel's ring does)
                h.reload.Set(h.refire.v > 0 ? std::min(1.0f, h.since.v / h.refire.v) : 1.0f);
            if (l.sub)
                h.sub.Set(static_cast<int>(l.sub));
            if (Fin(l.health) && l.health >= 0)
                h.health.Set(std::min(1.0f, l.health));
            if (l.homing)
                h.lock.Set(m.locked && l.locked);
            else
                h.lock.SetNone();
            if (Fin(l.reach) && l.reach > 0)
                h.reach.Set(l.reach);
            for (int i = 0; r.mountsRead && l.sub && i < r.nGuns && i < reticlemodel::kMaxGuns; ++i) // (its archetype: the reticle's read of it)
                if (static_cast<uint32_t>(r.guns[i].sub) == l.sub && r.guns[i].arch)
                    h.key.Set(r.guns[i].arch);
            w.launchers.push_back(h);
        }
    if (r.mountsRead)
        for (int i = 0; i < r.nLaunchers && i < reticlemodel::kMaxLaunchers; ++i)
        {
            const reticlemodel::Launcher& l = r.launchers[i];
            if (l.kind == reticlemodel::Kind::Launcher)
                continue; // (the weapon list's above)
            h2::Launcher h;
            h.kind.Set(l.kind == reticlemodel::Kind::Mine ? h2::kLaunchMine : h2::kLaunchCm);
            h.sub.Set(l.sub), h.lock.SetNone();
            if (l.arch)
                h.key.Set(l.arch);
            if (const MountRead* mr = mountOf(l.sub))
            {
                Word(h.munition, mr->munition), Refire(h, mr->refire, mr->elapsed);
                if (Fin(mr->health) && mr->health >= 0)
                    h.health.Set(std::min(1.0f, mr->health));
            }
            if (l.ammo >= 0)
                h.rounds.Set(l.ammo);
            w.launchers.push_back(h);
        }
    if (Fin(x.ourReach) && x.ourReach > 0)
        w.reach.Set(x.ourReach);

    // ---- supplies, input, the situation
    if (m.nano >= 0)
        out.supplies.nano.Set(m.nano);
    if (m.batt >= 0)
        out.supplies.batt.Set(m.batt);
    if (m.cm >= 0)
        out.supplies.cm.Set(m.cm);
    if (m.mines >= 0)
        out.supplies.mines.Set(m.mines);
    h2::Input& in = out.input;
    in.device.Set(m.kbm ? h2::kDeviceKeys : h2::kDevicePad);
    if (x.family >= 0 && x.family < h2::kPadFamilies)
        in.family.Set(x.family);
    Bind(in.fire, m.fireBtn), Bind(in.launch, m.launchBtn), Bind(in.targets, m.threatsBtn), Bind(in.torpedo, m.torpedoBtn);
    for (int i = 0; i < 4; ++i)
        Bind(in.slots[i], m.slotBtn[i]);
    if (x.subKeysRead) // (the keyboard's: a key, or none bound; a tap, as the game's commands)
        for (auto [b, k] : {std::pair{&in.subPrev, &x.subPrevKey}, std::pair{&in.subNext, &x.subNextKey}})
        {
            b->glyph.SetNone(), b->hold.Set(false);
            if (k->empty())
                b->key.SetNone();
            else
                b->key.Set(*k);
        }
    if (x.subPadRead)
        for (int i = 0; i < 3; ++i)
        {
            h2::Binding& b = i == 0 ? in.subPrev : i == 1 ? in.subNext : in.subWhole;
            const Reads::PartPress& q = x.subPad[i];
            b = h2::Binding(), b.key.SetNone(), b.glyph.SetNone(), b.with.SetNone(), b.hold.Set(q.hold);
            if (q.glyph >= 0)
                b.glyph.Set(q.glyph);
            if (q.glyph >= 0 && q.with >= 0)
                b.with.Set(q.with);
        }
    if (x.mouseFlightOn >= 0)
        in.mouseFlightOn.Set(x.mouseFlightOn != 0);
    if (x.dpadRead)
        for (int d = 0; d < 4; ++d)
        {
            h2::PadSlot& p = in.dpad[d];
            if (x.dpad[d] <= 0)
                p.action.SetNone(), p.word.SetNone();
            else
                p.action.Set(x.dpad[d]), Word(p.word, x.dpadWord[d]);
        }
    // ---- the middle of the screen: the cursor, the leads, the snap (shares of the screen); the target's mark (HUD 2's
    // projection, hud2_impl.h tMark)
    h2::Aim& aim = out.aim;
    if (x.cursorRead && x.W > 0 && x.H > 0 && Fin(x.cursorX) && Fin(x.cursorY))
        aim.x.Set(x.cursorX / x.W), aim.y.Set(x.cursorY / x.H);
    if (x.snapRead)
        aim.fireNow.Set(x.snapped);
    if (x.shipRead && x.W > 0 && x.H > 0 && Fin(x.shipBox[0]) && Fin(x.shipBox[1]) && Fin(x.shipBox[2]) && Fin(x.shipBox[3]))
        aim.sx0.Set(x.shipBox[0] / x.W), aim.sy0.Set(x.shipBox[1] / x.H), aim.sx1.Set(x.shipBox[2] / x.W), aim.sy1.Set(x.shipBox[3] / x.H);
    else if (x.scene == h2::kSceneFlight)
        aim.sx0.SetNone(), aim.sy0.SetNone(), aim.sx1.SetNone(), aim.sy1.SetNone();
    if (x.eyeRead)
        aim.eyeYaw.Set(x.eye[0]), aim.eyePitch.Set(x.eye[1]), aim.eyeRoll.Set(x.eye[2]);
    else if (x.scene == h2::kSceneFlight)
        aim.eyeYaw.SetNone(), aim.eyePitch.SetNone(), aim.eyeRoll.SetNone();
    if (x.leadsRead && x.W > 0 && x.H > 0)
        for (const Reads::LeadRead& l : x.leads)
        {
            if (!Fin(l.sx) || !Fin(l.sy))
                continue;
            h2::Lead d;
            d.id.Set(l.id), d.x.Set(l.sx / x.W), d.y.Set(l.sy / x.H), d.target.Set(l.target);
            d.cls.Set(l.cls >= h2::kLeadOther && l.cls <= h2::kLeadAsteroid ? l.cls : h2::kLeadOther);
            aim.leads.push_back(d);
        }
    if (m.target && m.targetId && x.W > 0 && x.H > 0)
    {
        if (m.tMark.onScreen && Fin(m.tMark.x) && Fin(m.tMark.y) && Fin(m.tMark.r))
            aim.tx.Set(m.tMark.x / x.W), aim.ty.Set(m.tMark.y / x.H), aim.tr.Set(m.tMark.r / x.H);
        else
            aim.tx.SetNone(), aim.ty.SetNone(), aim.tr.SetNone();
    }
    else if (!m.target)
        aim.tx.SetNone(), aim.ty.SetNone(), aim.tr.SetNone();
    // the target off the screen: its screen bearing (Model tMark.ang, 0 right clockwise, as Aim::ta); none on it or unread
    if (m.target && m.targetId && !m.tMark.onScreen && m.tMark.angOk && Fin(m.tMark.ang))
        aim.ta.Set(m.tMark.ang);
    else
        aim.ta.SetNone();
    // the game's two waypoint records (Model wMarks: 0 the player's first waypoint, 1 the objective's navmarker): on the
    // screen their place, off it their bearing; the range, the object's attitude and kind when read. Then the loot and the
    // other players' ships (Reads::moreWays) and the navigation line's points (Reads::nav)
    out.travel.ways.clear(), out.travel.spots.clear(), out.travel.line = h2::NavLine(), out.travel.view = h2::NavView();
    if (x.W > 0 && x.H > 0)
        for (int i = 0; i < 2; ++i)
        {
            const auto& wm = m.wMarks[i];
            if (!wm.on)
                continue;
            h2::Way way;
            way.kind.Set(i == 0 ? h2::kWayWaypoint : h2::kWayObjective);
            way.id.Set(wm.id);
            if (x.wayRange[i] >= 0 && Fin(x.wayRange[i]))
                way.range.Set(x.wayRange[i]);
            if (wm.onScreen && Fin(wm.x) && Fin(wm.y))
                way.x.Set(wm.x / x.W), way.y.Set(wm.y / x.H);
            else if (wm.angOk && Fin(wm.ang))
                way.x.SetNone(), way.y.SetNone(), way.ang.Set(wm.ang);
            else
                continue;
            if (x.wayAtt[i] >= 0)
                way.att.Set(x.wayAtt[i]);
            if (x.wayObj[i] >= 0)
                way.obj.Set(x.wayObj[i]);
            if (x.waySpeaks[i])
                way.speaks.Set(true);
            out.travel.ways.push_back(way);
        }
    if (x.W > 0 && x.H > 0)
    {
        for (const Reads::WayRead& r2 : x.moreWays)
        {
            h2::Way way;
            way.kind.Set(r2.kind), way.id.Set(r2.id), way.obj.Set(h2::kObjOther);
            if (r2.range >= 0 && Fin(r2.range))
                way.range.Set(r2.range);
            if (r2.onScreen && Fin(r2.x) && Fin(r2.y))
                way.x.Set(r2.x / x.W), way.y.Set(r2.y / x.H);
            else if (r2.angOk && Fin(r2.ang))
                way.ang.Set(r2.ang);
            else
                continue;
            if (r2.att >= 0)
                way.att.Set(r2.att);
            if (!r2.name.empty())
                way.name.Set(r2.name);
            if (r2.mate >= 0)
                way.mate.Set(r2.mate != 0);
            way.speaks.Set(r2.speaks);
            out.travel.ways.push_back(way);
        }
        for (const Reads::SpotRead& s : x.spots)
        {
            h2::SeenMark o;
            o.id.Set(s.id), o.kind.Set(s.kind), o.x.Set(s.x / x.W), o.y.Set(s.y / x.H), o.r.Set(s.r / x.H);
            if (s.att >= 0)
                o.att.Set(s.att);
            if (s.range >= 0)
                o.range.Set(s.range);
            o.hot.Set(s.hot), o.speaks.Set(s.speaks), o.watched.Set(s.watched), o.player.Set(s.player);
            if (!s.name.empty())
                o.name.Set(s.name);
            out.travel.spots.push_back(std::move(o));
        }
        FillNav(x, out.travel);
    }
    {
        h2::GameColours& gc = out.travel.colours;
        h2::Fact<uint32_t>* f[5] = {&gc.hostile, &gc.friendly, &gc.neutral, &gc.waypoint, &gc.group};
        for (int i = 0; i < 5; ++i)
            if (x.gameCol[i] >= 0)
                f[i]->Set(static_cast<uint32_t>(x.gameCol[i]));
            else
                f[i]->SetNone();
    }
    out.travel.lineKind.Set(x.nav.to == 1 ? h2::kWayObjective : h2::kWayWaypoint);

    h2::Situation& s = out.situation;
    s.combat.Set(m.fight), s.autopilot.Set(m.ap), s.tail.Set(r.tail);
    if (r.tail && x.tailShip)
        s.tailId.Set(x.tailShip);
    else
        s.tailId.SetNone();
    if (x.travel >= 0)
        s.travel.Set(x.travel > 0);
    if (x.scanned >= 0)
        s.scanned.Set(x.scanned > 0);
    if (x.field >= 0)
        s.field.Set(x.field > 0);
    if (x.ahead >= 0)
        s.ahead.Set(x.ahead > 0);
    if (x.thrown >= 0)
        s.thrown.Set(x.thrown > 0);
    if (x.reached >= 0)
        s.reached.Set(x.reached > 0);
    if (Fin(thr.scanRange) && thr.scanRange > 0)
        s.nearRange.Set(thr.scanRange);
    else
        s.nearRange.SetNone();
    for (int i = 0; i < 2; ++i)
    {
        h2::Hit& h = s.hits[i];
        if (i < r.nHits)
        {
            h.band.Set(r.hits[i].band);
            if (Fin(r.hits[i].loss))
                h.share.Set(std::min(1.0f, std::max(0.0f, r.hits[i].loss)));
            if (Fin(r.hits[i].side))
                h.side.Set(r.hits[i].side);
            const int b = r.hits[i].band ? 1 : 0; // (where it came from: its band's attacker this frame, Reads::hitYaw)
            if (Fin(x.hitYaw[b]) && Fin(x.hitPitch[b]))
                h.yaw.Set(x.hitYaw[b]), h.pitch.Set(x.hitPitch[b]);
            else
                h.yaw.SetNone(), h.pitch.SetNone();
        }
        else
            h.band.SetNone(), h.share.SetNone(), h.side.SetNone(), h.yaw.SetNone(), h.pitch.SetNone();
    }
}
} // namespace h2gamefill
