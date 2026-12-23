// HUD 2's debug states' model (`hud2 sim <name>`, hud2_sim.h names them): what each state paints over the model, moved
// out of hud2_data.cpp Simulate (27 Nov 2026) so that the game's `hud2 sim` and the design bench's situations
// (tools\bench\situation.h, `flbench made`) run one fill. Game-free (tools\test\module_lint.py
// BENCH_CORE): what the fill needs of its host comes through `h`, a struct of the caller's with
//   void AddCtx(presets::Action a, const wchar_t* label, bool dock = false)  - a context prompt in the current form
//   void AlertPrompt(presets::Action a, const wchar_t* label)                - an alert card's prompt (AlertPromptAdd's rule)
//   void TorpedoPrompt(Model& m, presets::Action a)                          - the torpedo row's prompt
//   void TractorCtx(bool aFree)                                              - the tractor's prompts
//   bool& combat                       - the fight rule's flag (the game's g_combat: Slow's, recomputed live at 10 Hz)
//   float W, H                         - the screen's size (pixels)
//   int lootN; std::wstring lootName, lootDist - debug `hud2 simloot` (0: off)
// The game's hooks are hud2_data.cpp's statics (its MakePrompt reads the player's bindings and keymap); the bench's make
// the pad form's prompts from the preset's table. The target's place (`hud2 simmark`) stays the game's (it reads its clock).
// Slow's prompts of the bindings (SlowPrompts below), an alert card's answer (AlertPromptAdd), the torpedo row's prompt
// (TorpedoRowPrompt) and the keyboard's command of an action (KeyCmdOf) are one rule here too, for the game and the made set.
#pragma once
#include "hud2_impl.h"
#include "game/screens/reticle_rules.h"
#include "h2/h2_buttonnames.h" // (the pad's MAP: the Neural Net's word for the map, one table)
#include "ui/presets.h"

#include <algorithm>
#include <cstring>
#include <cwchar>
#include <string>

namespace hud2
{
// The holographic reticle's facts' half that HUD 2's model holds (reticlerules::HudIn), one mapping for the game's
// ReticleFrame (hud2_data.cpp ReticleIn adds the ship's own reads: its archetypes, capacities, batteries and nanobots, the
// hit report) and the design bench's situations (tools\bench\situation.h FillFrame: a filled model's facts, FrameIn::reticle).
inline void ReticleOf(const Model& m, reticlerules::HudIn& in)
{
    in.hull = m.hull, in.shield = m.shield, in.power = m.power, in.speed = m.speed, in.throttle = m.throttle;
    in.boost = m.boost, in.charge = m.charge, in.chargeLeft = m.chargeLeft, in.cruiseWait = m.cruiseWait;
    in.shieldUp = m.shieldUp, in.kill = m.kill, in.reverse = m.reverse, in.burner = m.burner, in.tail = m.tail;
    in.cruise = m.cruise, in.missiles = m.missiles;
    in.lane = m.man && m.manName == L"TRADE LANE"; // (the ride itself; the maneuver is read at 10 Hz)
    in.zone = m.radiation;                           // (exe::RadiationZone: the ship stands in a zone with damage)
}

// A prompt's button in the pad's form (`p.label` set by the caller): the table's button for the action, a hold when it
// sits on the hold slot; the hand-back on a stick click. False when the action has no button: the prompt is not offered.
// (The keyboard form's keys are the game's keymap: hud2_data.cpp MakePrompt.)
inline bool PadPrompt(Prompt& p, presets::Action a, const presets::Table& t)
{
    if (a == presets::Action::Handback)
        for (glyphs::Id s : {glyphs::LS, glyphs::RS})
            if (t.b[s].tap == a)
                return p.btn = s, true;
    int slot = 0;
    if (!presets::Find(t, a, p.btn, slot))
        return p.btn = glyphs::COUNT, false;
    p.hold = slot == 1, p.twice = slot == 2;
    return true;
}

// The lane a context prompt takes (decision 4: the prompts hug the bottom-left and the bottom-
// right, the centre bottom clear): by the corners' jobs (hud2_presets.md 1.1: bottom-left your ship, bottom-right
// what you fire and use) - the ship's movement and control (dock, go to, cruise, free flight and the aborts, reverse, the
// autopilot and its goals, the map) left beside the ship panel; what you fire, use or target (the turret, the tractor,
// the targeting prompts) right beside the loadout.
inline int CtxSide(presets::Action a, const wchar_t* label)
{
    using A = presets::Action;
    switch (a)
    {
    case A::Turret:
    case A::Tractor: // ([X] TRACTOR n: TractorCtx, hud2_flight.md 6.7)
    case A::TargetSmart:
    case A::TargetNearest:
    case A::TargetPicker: return 1;
    case A::Context: return label && wcsncmp(label, L"TRACTOR", 7) == 0 ? 1 : 0;
    default: return 0;
    }
}

// a lane's prompts in HUD 2's lists: three a lane (OW 2215 "Split by kind": the movement lane right of the target list, the
// use lane left of the weapons)
inline bool LaneFull(const Model& m, int side)
{
    int n = 0;
    for (int i = 0; i < m.nLanes; ++i)
        n += m.lanes[i].side == side ? 1 : 0;
    return n >= 3 || m.nLanes >= static_cast<int>(std::size(m.lanes));
}
// A made prompt into the context line, while it holds under three, and into HUD 2's lanes, while its lane holds under three
// (the caller checked one has room): its lane, one prompt per button in each.
inline void PushCtx(Model& m, Prompt p, presets::Action a, const wchar_t* label)
{
    p.side = CtxSide(a, label);
    auto same = [&](const Prompt& q) { return p.key.empty() ? q.btn == p.btn : q.key == p.key; };
    // (one prompt per button: the round 3 critique, X TURRET (hold) beside X LOOT (tap) - one glyph, two meanings)
    if (m.nCtx < 3 && std::none_of(m.ctx, m.ctx + m.nCtx, same))
        m.ctx[m.nCtx++] = p;
    if (!LaneFull(m, p.side) && std::none_of(m.lanes, m.lanes + m.nLanes, same))
        m.lanes[m.nLanes++] = p;
}
// Whether a context prompt names what the player just did, `did` as a prompt: the button with its press, or the key. It wakes the
// prompts (hud2.cpp NoteAction), whatever the action and the device
inline bool LaneNames(const Model& m, const Prompt& did)
{
    if (did.key.empty() && did.btn == glyphs::COUNT)
        return false;
    return std::any_of(m.lanes, m.lanes + m.nLanes, [&](const Prompt& p) { return p.key == did.key && p.btn == did.btn && p.hold == did.hold && p.twice == did.twice; });
}

// ---- The prompts of the form's bindings that Slow writes at each 10 Hz pass (hud2_data.cpp Slow, ahead of the list's fill;
// the bench's made set before each case's fill, tools\bench\madeset.h FillFrame): ONE list for both. `h`, the caller's:
//   bool Make(Prompt& p, presets::Action a, const wchar_t* label) - the action's prompt in the current form (false: none here)
//   std::wstring Key(KeyCmd c)                                    - the keyboard's key of a command (the keymap's; "" unbound)
//   std::wstring AutopilotKey()                                   - the autopilot's key ([Controller] autopilot_key)
// The keyboard commands HUD 2 names a key of, ONE list: each is the game's own name of the command, its enumerator in
// core\game\fl.h (fl::Cmd) and its `nickname` in DATA\INTERFACE\keymap.ini alike, so the game takes fl::<name> (hud2_data.cpp
// GameCmd) and the bench the name's text (KeyCmdName, tools\bench\kbm_keys.h) from this one list (WEAPON_GROUP1..6 in a row).
#define FLV_HUD2_KEY_CMDS(X)                                                                                                   \
    X(USER_MANEUVER_FREE_FLIGHT)                                                                                               \
    X(USER_MANEUVER_GOTO)                                                                                                      \
    X(USER_MANEUVER_DOCK)                                                                                                      \
    X(USER_MANEUVER_FORMATION)                                                                                                 \
    X(USER_MANEUVER_BRAKE_REVERSE)                                                                                             \
    X(USER_CLEAR_TARGET)                                                                                                       \
    X(USER_NEXT_ENEMY)                                                                                                         \
    X(USER_CLOSEST_ENEMY)                                                                                                      \
    X(USER_CONTACT_LIST)                                                                                                       \
    X(USER_WEAPON_GROUP1)                                                                                                      \
    X(USER_WEAPON_GROUP2)                                                                                                      \
    X(USER_WEAPON_GROUP3)                                                                                                      \
    X(USER_WEAPON_GROUP4)                                                                                                      \
    X(USER_WEAPON_GROUP5)                                                                                                      \
    X(USER_WEAPON_GROUP6)                                                                                                      \
    X(USER_TRACTOR_BEAM)                                                                                                       \
    X(USER_COLLECT_LOOT)                                                                                                       \
    X(USER_CRUISE)                                                                                                             \
    X(USER_AFTERBURN)                                                                                                          \
    X(USER_NAV_MAP)                                                                                                            \
    X(USER_REPAIR_HEALTH)                                                                                                      \
    X(USER_REPAIR_SHIELD)                                                                                                      \
    X(USER_LAUNCH_COUNTERMEASURES)                                                                                             \
    X(USER_LAUNCH_MINES)                                                                                                       \
    X(USER_LAUNCH_MISSILES)                                                                                                    \
    X(USER_LAUNCH_TORPEDOS)                                                                                                    \
    X(USER_LAUNCH_CRUISE_DISRUPTORS)                                                                                           \
    X(USER_FIRE_WEAPONS)                                                                                                       \
    X(USER_AUTO_TURRET)
enum class KeyCmd
{
    None = -1,
#define FLV_HUD2_KEY_CMD(c) c,
    FLV_HUD2_KEY_CMDS(FLV_HUD2_KEY_CMD)
#undef FLV_HUD2_KEY_CMD
};
// the command's name (keymap.ini's nickname); null: None
inline const char* KeyCmdName(KeyCmd c)
{
    switch (c)
    {
#define FLV_HUD2_KEY_CMD(c)                                                                                                    \
    case KeyCmd::c: return #c;
        FLV_HUD2_KEY_CMDS(FLV_HUD2_KEY_CMD)
#undef FLV_HUD2_KEY_CMD
    default: return nullptr;
    }
}
// The command an action sends from the keyboard (the keyboard form's keycap names its key; `loot`: the context's tractor
// form, one item); None: no command (the autopilot's and the goal panel's keys are [Controller] autopilot_key's)
inline KeyCmd KeyCmdOf(presets::Action a, bool dock, bool loot = false)
{
    if (const char* const name = presets::CommandOf(a, dock, loot)) // (one table: core\ui\presets.cpp kCommands; one with no keycap in this HUD is not in the list)
        for (int c = 0; const char* const is = KeyCmdName(static_cast<KeyCmd>(c)); ++c)
            if (!strcmp(is, name))
                return static_cast<KeyCmd>(c);
    return KeyCmd::None;
}
// the keyboard form's card and maneuver keys (Slow writes them in the keyboard form only; the pad form leaves them as they
// were); the groups' keys by the rows' numbers as the last pass left them
template <class H> void KeyboardKeys(Model& m, H& h)
{
    auto key = [&](Prompt& p, KeyCmd c) {
        p = Prompt();
        p.key = h.Key(c);
    };
    key(m.manBtn[0], KeyCmd::USER_MANEUVER_FREE_FLIGHT);
    key(m.manBtn[1], KeyCmd::USER_MANEUVER_GOTO);
    key(m.manBtn[2], KeyCmd::USER_MANEUVER_DOCK);
    key(m.manBtn[3], KeyCmd::USER_MANEUVER_FORMATION);
    m.manBtn[4] = Prompt();
    m.manBtn[4].key = h.AutopilotKey();
    key(m.clearBtn, KeyCmd::USER_CLEAR_TARGET);
    key(m.nextEnemyBtn, KeyCmd::USER_NEXT_ENEMY);
    for (int g = 0; g < 3; ++g)
        key(m.groupBtn[g], static_cast<KeyCmd>(static_cast<int>(KeyCmd::USER_WEAPON_GROUP1) + std::clamp(m.groupNum[g], 1, 6) - 1));
}
template <class H> void SlowPrompts(Model& m, H& h)
{
    using A = presets::Action;
    // the list's header and the enemy cue; the targeting press's word: what it does with this pass's target and enemies
    h.Make(m.threatsBtn, A::TargetPicker, nullptr);
    if (!h.Make(m.nextBtn, A::TargetSmart, nullptr))
        h.Make(m.nextBtn, A::NextEnemy, nullptr);
    for (const A a : {A::TargetSmart, A::TargetNearest})
        if (h.Make(m.nearestBtn, a, presets::TargetPressWord(a, m.target, m.enemies > 0)))
            break;
    if (m.kbm)
        KeyboardKeys(m, h);
    // the loadout's slots, fire and launch
    h.Make(m.slotBtn[0], A::Nanobot, nullptr);
    h.Make(m.slotBtn[1], A::Battery, nullptr);
    h.Make(m.slotBtn[2], A::Cm, nullptr);
    h.Make(m.slotBtn[3], A::Mine, nullptr);
    m.fireBtn2 = Prompt();
    m.fireBtn2.btn = glyphs::COUNT;
    if (!h.Make(m.fireBtn, A::Fire, nullptr) && !m.kbm) // weapon_groups 2: a button per group
    {
        h.Make(m.fireBtn, A::FireGroup1, nullptr);
        h.Make(m.fireBtn2, A::FireGroup2, nullptr);
    }
    if (!h.Make(m.launchBtn, A::Missile, nullptr))
        h.Make(m.launchBtn, A::Torpedo, nullptr);
    // the NeuroNet chip; the tractor's glyph for Focus's band (LOOT n; Standard's tractor is the right lane's TRACTOR n:
    // TractorCtx, hud2_flight.md 6.7); the pad's picker and wheel; the pad's clear-target for the card's top row (the
    // keyboard form's key is set with the card, above)
    h.Make(m.neuro, A::Hub, nullptr);
    h.Make(m.tractorBtn, A::Tractor, nullptr);
    h.Make(m.pickerBtn, A::TargetPicker, nullptr);
    h.Make(m.wheelBtn, A::ActionWheel, nullptr);
    if (!m.kbm)
        h.Make(m.clearBtn, A::ClearTarget, nullptr);
}
// An alert card's answer: at most two (no button for it on this device: its word, the button when the other is used).
// False: the card holds two already
template <class H> bool AlertPromptAdd(Model& m, H& h, presets::Action a, const wchar_t* label)
{
    if (m.nAlertPrompts >= 2)
        return false;
    h.Make(m.alertPrompts[m.nAlertPrompts++], a, label);
    return true;
}
// The torpedo row's prompt (the game's loadout pass and debug states, hud2_data.cpp TorpedoPrompt; the made set's,
// tools\bench\madeset.h): the pad's glyph and "HOLD" in the row's text when it is a hold (RB: not a tap, GitHub issue 5), the
// keyboard form's key in the text (a keycap does not fit the 0.030 pitch beside the launcher's)
template <class H> void TorpedoRowPrompt(Model& m, H& h, presets::Action a)
{
    h.Make(m.torpedoBtn, a, nullptr);
    const std::wstring sep = std::wstring(L"  ") + static_cast<wchar_t>(0x00B7) + L"  ";
    if (!m.torpedoBtn.key.empty())
        m.torpedo = m.torpedoBtn.key + sep + m.torpedo, m.torpedoBtn = Prompt();
    else if (m.torpedoBtn.hold || m.torpedoBtn.twice)
        m.torpedo = presets::PressMark(m.torpedoBtn.hold ? 1 : 2) + sep + m.torpedo;
}

template <class Hooks> void SimFill(Model& m, const std::string& sim, Hooks& h)
{
    using namespace hud2kit;
    static const wchar_t kSimDot[] = L" \u00B7 "; // (not kDot: hud2_data.cpp's file-scope kDot is in scope where this is included)
    if (sim.empty())
        return;
    const bool longList = sim == "alertlist" || sim == "alertlistpad"; // (GitHub issue 35's scene, both forms)
    const bool combat = sim == "combat" || sim == "torpedo" || sim == "critical" || longList;
    m.hull = combat ? 0.88f : 1, m.shield = combat ? 0.22f : 1, m.power = combat ? 0.64f : 1, m.boost = combat ? 0.45f : 1;
    if (sim == "critical") // (the ring's low states: the flashes, the hull's bloom)
        m.hull = 0.18f, m.shield = 0.10f;
    m.shieldUp = sim != "shielddown";
    if (!m.shieldUp) // (the shield failed and rebuilds: its arc's pulse and DOWN)
        m.hull = 0.55f, m.shield = 0.08f;
    if (sim == "lowenergy") // (the energy meter near empty: both ends drained towards the middle, GitHub issue 28)
        m.power = 0.12f;
    m.speed = combat ? 84.0f : sim == "dock" ? 300.0f : sim == "lane" ? 2600.0f : 80.0f;
    m.cruise = sim == "cruise" ? 1 : sim == "dock" ? 2 : 0;
    m.cruiseWait = sim == "disrupt" ? 0.6f : 0; // (from "dock" to "disrupt": cruise broken, its bloom out and the red run-down)
    m.charge = 0.58f, m.chargeLeft = 2.1f;
    m.nano = 3, m.batt = 3, m.cm = 12, m.mines = 8, m.ammo = 36, m.launcher = L"JAVELIN";
    m.groups[0] = L"Azrael  \u00B7  Lavablade Mk II", m.groups[1] = L"Azrael", m.groups[2] = L"Lavablade Mk II";
    m.nGroups = 3, m.activeGroup = 0, m.realGroups = true, m.ungrouped.clear();
    m.torpedo.clear(), m.torpedoAmmo = -1;
    if (sim == "torpedo") // (the torpedo row takes the third group's line)
        m.nGroups = 2, m.torpedo = L"TORPEDO MK I", m.torpedoAmmo = 6, h.TorpedoPrompt(m, presets::Action::Torpedo);
    m.holdUsed = 12, m.holdCap = 40, m.credits = 4250;
    m.nEscorts = 0;
    m.man = false, m.ap = false, m.progress = -1, m.eta.clear(), m.wait.clear(), m.info.clear(), m.infoTractor = 0, m.event.clear();
    m.timer.clear(), m.tMission = false;
    m.target = true;
    // (the off-screen reads at their defaults: a state is the same whatever the live camera, target or waypoints show)
    m.tMark.ang = 0, m.tMark.angOk = false;
    for (Model::WayMark& w : m.wMarks)
        w = Model::WayMark();
    m.tBars = false, m.tLevel = -1;
    m.missiles = 0;
    m.tail = sim == "hazard", m.tailAng = 130, m.radiation = sim == "hazard", m.lag = sim == "hazard";
    // the cue's states (UI_HUD2_GROUP_CUE.md 8), every one on the row at once
    m.nCue = 0, m.cueShow = false;
    if (sim == "groups")
    {
        const wchar_t chars[5] = {L'1', L'2', L'3', L'M', L'T'};
        for (int i = 0; i < 5; ++i)
            m.cue[i] = Model::CueMark(), m.cue[i].ch = chars[i];
        m.cue[0].selected = true, m.cue[0].litA = 1, m.cue[1].litA = 1, m.cue[3].litA = 1, m.cue[3].locked = true, m.cue[4].reload = 0.33f;
        m.nCue = 5, m.cueDigits = 3, m.cueShow = true, m.cueAnyLit = true;
    }
    m.nThreats = 0;
    m.alertLeft = 0, m.held[0].left = m.held[1].left = 0;
    m.hot[0] = m.hot[1] = m.hot[2] = m.hot[3] = false;
    m.locked = false;
    m.tName = L"Fort Bush", m.tFaction = L"Liberty Police", m.tClass = L"POLICE BASE", m.tDist = L"3.4 km";
    m.tAtt = L"FRIENDLY", m.tCol = kFriend, m.tIcon = flicons::Station;
    m.objective = L"Dock at Fort Bush", m.protect = -1;
    m.state = State::Calm;
    m.nCtx = 0, m.nLanes = 0;
    using A = presets::Action;
    if (combat)
    {
        m.state = State::Combat;
        m.objective = L"Protect the armored transport", m.protect = 0.62f;
        m.tName = L"Dustin Leinenbach", m.tFaction = L"Rogues", m.tClass = L"FIGHTER", m.tLevel = 3, m.tDist = L"427 m";
        m.tAtt = L"HOSTILE", m.tCol = kHostile, m.tIcon = flicons::Enemy, m.tBars = true, m.tShield = 0.30f, m.tHull = 0.74f;
        m.threats[0] = {L"Charles Emerson", L"460 m", kHostile}, m.threats[1] = {L"Bart Kessler", L"1.2 km", kHostile};
        m.nThreats = 2;
        m.escorts[0] = {L"Escort 1 \u00B7 Charackli", 1.0f}, m.escorts[1] = {L"Escort 2 \u00B7 Cazamias", 0.7f};
        m.escorts[2] = {L"Escort 3 \u00B7 Carlson", 0.35f};
        m.nEscorts = 3;
        m.missiles = 1, m.missileAng[0] = 28, m.hitAng = 200, m.hitAge = 0.2f;
        m.alert = L"SHIELD FAILING", m.alertCol = kHostile, m.alertLeft = 3, m.nAlertPrompts = 0, m.alertSide = -1;
        m.alertNone.clear();
        h.AlertPrompt(A::Battery, L"BATTERY");
        m.hot[1] = true, m.hotCol[1] = kShield, m.hot[2] = true, m.hotCol[2] = kHostile;
        m.locked = true;
        // the targeting display on a target that stands still: the lint reads the form, its numbers as a live one's
        m.targetId = 424242, m.tMark.onScreen = true, m.tMark.x = 0.62f * h.W, m.tMark.y = 0.38f * h.H, m.tMark.r = 0.02f * h.H;
        h.AddCtx(A::Reverse, L"REVERSE");
        h.AddCtx(A::Turret, L"TURRET VIEW");
        if (longList)
        {
            static const wchar_t* const kNames[7] = {L"Von Claussen", L"Bernhard Trautermann", L"Wolf Vorkeuffer", L"Norman Dethmar",
                                                     L"Ulrich Roeser", L"Markus Semmerling", L"Arno Schroder"};
            for (int i = 0; i < 7; ++i)
                m.threats[i] = {kNames[i], L"458 m", kHostile};
            m.nThreats = 7, m.list = true, m.listTotal = 7, m.listFirst = 0, m.kbm = sim == "alertlist";
            m.alert = L"MISSILE INCOMING", m.alertSide = 1, m.nAlertPrompts = 0;
            h.AlertPrompt(A::Cm, L"COUNTERMEASURE");
        }
    }
    else if (sim == "travel")
    {
        h.AddCtx(A::Context, L"DOCK", true); // (the LB hints have their own spots)
        h.AddCtx(A::Cruise, L"CRUISE"); // (the cruise prompt in this line, every preset - Slow's rule, B13 / hud2_flight.md 6.2)
        m.place = L"NEW YORK  \u00B7  LIBERTY SPACE", m.placeLeft = 5;
    }
    else if (sim == "cruise")
    {
        m.state = State::CruiseCharge;
        m.man = true, m.manName = L"CRUISE CHARGING", m.manCol = kCyan, m.manIcon = flicons::Cruise, m.manDest.clear();
        h.AddCtx(A::Cruise, L"CANCEL CRUISE"); // (the cancel in this line, every preset - Slow's rule, B13 / hud2_flight.md 6.2)
        h.AddCtx(A::Context, L"DOCK", true);
    }
    else if (sim == "dock")
    {
        m.state = State::Autopilot;
        m.man = true, m.manName = L"DOCK", m.manCol = kActive, m.manIcon = flicons::Dock, m.manDest = L"FORT BUSH";
        m.ap = true, m.progress = 0.62f, m.eta = L"0:12";
        h.AddCtx(A::FreeFlight, L"ABORT DOCK");
        h.AddCtx(A::Autopilot, L"TAKE CONTROL");
    }
    else if (sim == "lane")
    {
        m.state = State::Maneuver;
        m.objective = L"Dock at Manhattan";
        m.man = true, m.manName = L"TRADE LANE", m.manCol = kActive, m.manIcon = flicons::Lane, m.manDest = L"MANHATTAN";
        m.progress = 0.35f, m.eta = L"9 rings  \u00B7  0:48";
        m.tName = L"Manhattan", m.tFaction = L"Liberty", m.tClass = L"PLANET", m.tDist = L"38 km", m.tIcon = flicons::Planet;
        h.AddCtx(A::Hub, h2::ButtonWord(h2::kBnMap));
    }
    // ---- the presets' other contexts (UI_HUD2_PRESETS.md 6 step 2; UI_SPEC.json hud2_presets contexts). Each fills only
    // what Slow fills in that real situation (the code path named per branch); the fight rule (g_combat: the threat
    // list, the calm fades) and m.fight are the sim's own here - Slow recomputes them live every 10 Hz pass.
    else
    {
        auto calm = [&]() { h.combat = false, m.fight = false, m.loot = 0, m.turret = false, m.enemies = 0; };
        // a fight as Slow reads it: hostiles near (g_combat), the threat rows (hostiles other than the target, 2 rows),
        // the Combat state's context line (REVERSE, TURRET)
        auto fight = [&]()
        {
            h.combat = true, m.fight = true, m.loot = 0, m.turret = false, m.enemies = 0;
            m.state = State::Combat;
            m.hull = 0.88f, m.shield = 0.55f, m.power = 0.64f, m.speed = 84.0f, m.cruise = 0;
            m.objective = L"Destroy the Hostile Ships";
            m.threats[0] = {L"Charles Emerson", L"460 m", kHostile}, m.threats[1] = {L"Bart Kessler", L"1.2 km", kHostile};
            m.nThreats = 2;
        };
        auto hostileFighter = [&]()
        {
            m.target = true;
            m.tName = L"Dustin Leinenbach", m.tFaction = L"Rogues", m.tClass = L"FIGHTER", m.tLevel = 3, m.tDist = L"427 m";
            m.tAtt = L"HOSTILE", m.tCol = kHostile, m.tIcon = flicons::Enemy, m.tBars = true, m.tShield = 0.30f, m.tHull = 0.74f;
        };
        if (sim == "ap") // the autopilot travelling (m.ap = g_ctx.autopilot, apmode::Verb + its target's name; no
        {                // maneuver chip: it steers itself), cruising - calm flight (the calm fades)
            calm();
            m.state = State::Autopilot;
            m.ap = true, m.apMode = L"TRAVEL TO MANHATTAN";
            m.cruise = 2, m.speed = 300.0f;
            m.objective = L"Dock at Manhattan";
            m.tName = L"Manhattan", m.tFaction = L"Liberty", m.tClass = L"PLANET", m.tDist = L"38 km", m.tIcon = flicons::Planet;
            h.AddCtx(A::Autopilot, L"TAKE CONTROL");
            h.AddCtx(A::GoalPanel, L"GOALS");
        }
        else if (sim == "apwait") // the objective run waiting (Mode Off with g_obj.on: "MISSION"; WaitReason LeadStall)
        {
            calm();
            m.state = State::Autopilot;
            m.ap = true, m.apMode = L"MISSION", m.wait = L"WAITING FOR THE LEADER";
            m.speed = 0;
            m.objective = L"Follow Walker to the New York Jump Gate";
            m.target = false;
            h.AddCtx(A::Autopilot, L"TAKE CONTROL");
            h.AddCtx(A::GoalPanel, L"GOALS");
        }
        else if (sim == "turret") // turret view in a fight (g_ctx.turret: the TURRET VIEW chip, EXIT TURRET)
        {
            fight();
            hostileFighter();
            m.state = State::Turret;
            m.turret = true;
            h.AddCtx(A::Turret, L"EXIT TURRET");
        }
        else if (sim == "formation") // the game's formation directive (pilot op 10: FORMATION + the leader's call sign,
        {                            // the bar toward the leader), the members as escorts (form.leader), cruising
            calm();
            m.state = State::Maneuver;
            m.man = true, m.manName = L"FORMATION", m.manIcon = flicons::Formation, m.manCol = kActive, m.manDest = L"WALKER";
            m.progress = 0.94f, m.eta = L"0:00"; // (the leader a few tens of metres ahead at cruise speed)
            m.cruise = 2, m.speed = 300.0f;
            m.objective = L"Follow Walker to the New York Jump Gate";
            m.target = false;
            m.escorts[0] = {L"Walker", 1.0f}, m.nEscorts = 1;
            h.AddCtx(A::FreeFlight, L"LEAVE FORMATION");
        }
        else if (sim == "jump" || sim == "letterbox") // the gate's sequence (hudinfo::Jumping: JUMP toward the far
        {                                             // system, the countdown, no bar); letterbox = its tunnel (Update)
            calm();
            m.state = State::Maneuver;
            m.man = true, m.manName = L"JUMP", m.manIcon = flicons::JumpGate, m.manCol = kCyan, m.manDest = L"NEW YORK";
            m.eta = sim == "jump" ? L"0:04" : L"0:01";
            m.speed = sim == "jump" ? 40.0f : 0.0f;
            m.objective = L"Follow Walker to the New York Jump Gate";
            m.tName = L"New York Jump Gate", m.tFaction = L"Liberty", m.tClass = L"JUMP GATE", m.tDist = L"320 m";
            m.tIcon = flicons::JumpGate;
            h.AddCtx(A::Hub, h2::ButtonWord(h2::kBnMap));
        }
        else if (sim == "loot" && h.lootN > 0) // debug `hud2 simloot` (issue 78's scene): calm after a fight, nothing
        {                                      // targeted, the nearest loot named - [A] TRACTOR <name> . <dist>,
            calm();                            // [X] TRACTOR ALL n, [Y] CRUISE as Slow's calm state builds them
            m.target = false;
            m.loot = h.lootN, m.lootName = h.lootName, m.lootDist = h.lootDist;
            h.TractorCtx(true);
            h.AddCtx(A::Cruise, L"CRUISE");
        }
        else if (sim == "loot") // loot in the tractor's reach (m.loot: TRACTOR 3 in the right lane, hud2_flight.md 6.7), the loot
        {                       // targeted (class LOOT, no attitude: neutral, no bars), the beam pulling (TRACTOR ACTIVE)
            calm();
            m.speed = 20.0f;
            m.loot = 3;
            m.tName = L"Scrap Metal", m.tFaction.clear(), m.tClass = L"LOOT", m.tDist = L"180 m";
            m.tAtt = L"NEUTRAL", m.tCol = kNeutral, m.tIcon = flicons::Loot;
            m.info = hud2::kTractorActive, m.infoTractor = static_cast<int>(m.info.size());
            m.tLootReach = true;
            m.lootName = L"Scrap Metal", m.lootDist = L"180 m";
            h.TractorCtx(true); // ([A] TRACTOR SCRAP METAL . 180 m, [X] TRACTOR ALL 3)
        }
        else if (sim == "capital") // a fight with a capital ship targeted (ClassName: BATTLESHIP); no sub-target row:
        {                          // HUD 2 draws none yet (hud2_presets.md 1.3, step 6)
            fight();
            m.objective = L"Take out the Nomad Ships";
            m.target = true;
            m.tName = L"Nomad Battleship", m.tFaction = L"Nomads", m.tClass = L"BATTLESHIP", m.tLevel = -1, m.tDist = L"2.4 km";
            m.tAtt = L"HOSTILE", m.tCol = kHostile, m.tIcon = flicons::Enemy, m.tBars = true, m.tShield = 0.80f, m.tHull = 0.95f;
            m.threats[0] = {L"Nomad Fighter", L"640 m", kHostile}, m.threats[1] = {L"Nomad Fighter", L"1.1 km", kHostile};
            h.AddCtx(A::Reverse, L"REVERSE");
            h.AddCtx(A::Turret, L"TURRET VIEW");
        }
        else if (sim == "notarget") // a fight with nothing targeted (hostiles near, no target: the pad's LB hints at full
        {                           // alpha in the card's corner, no threat list - ListShown wants a target on the pad;
            fight();                // under them the enemies cue, DrawEnemyCue: the maintainer)
            m.target = false;
            m.enemies = 3;
            h.AddCtx(A::Reverse, L"REVERSE");
            h.AddCtx(A::Turret, L"TURRET VIEW");
        }
        else if (sim == "offscreen") // the destination targeted behind the ship: HUD 2 draws the card as on screen (it
        {                            // keeps no on / off-screen state yet); the direction is the game's native arrow
            calm();
            m.cruise = 2, m.speed = 300.0f;
            m.objective = L"Dock at Manhattan";
            m.tName = L"Manhattan", m.tFaction = L"Liberty", m.tClass = L"PLANET", m.tDist = L"38 km", m.tIcon = flicons::Planet;
            h.AddCtx(A::FreeFlight, L"CANCEL CRUISE");
            h.AddCtx(A::Context, L"DOCK", true);
        }
        else if (sim == "comm") // a dock approach under a mission timer while a comm line shows (the presets' comms:
        {                       // the event yields to the comm surface, TIME stays): g_simComm forces the surface
            calm();
            m.speed = 120.0f;
            m.state = State::Maneuver;
            m.man = true, m.manName = L"DOCK", m.manCol = kActive, m.manIcon = flicons::Dock, m.manDest = L"FORT BUSH";
            m.progress = 0.62f, m.eta = L"0:12";
            m.event = std::wstring(L"DOCKING GRANTED") + kSimDot +L"BAY 3";
            m.info = m.timer = L"TIME 1:42";
            h.AddCtx(A::FreeFlight, L"ABORT DOCK");
        }
    }
}
} // namespace hud2
