// HUD 2's model: the data at its own rates (Fast, Slow), the key names, prompts and alerts, the mock-ups. hud2.cpp runs the frame.
#include "hud2.h"

#include "dimouse.h"
#include "game/gamekeys.h"
#include "game/fl.h"
#include "game/aim.h"
#include "game/apmode.h"
#include "game/countdown.h"
#include "ui/views.h"
#include "flexe.h"
#include "ui/flufaware.h" // FLUF's windows: the parts under them step back
#include "game/ai.h"
#include "game/contextact.h"
#include "game/maneuverbar.h"
#include "game/flicons.h"
#include "game/flight.h"
#include "game/hudinfo.h"
#include "ui/hud_rows.h"
#include "game/indicators.h"
#include "game/render.h"
#include "game/shipname.h"
#include "game/space.h"
#include "game/systemname.h"
#include "game/tractorfail.h"
#include "game/promptshow.h"
#include "game/hudwake.h"
#include "hudhost.h"
#include "hud2_click.h"
#include "hud2_frame.h" // (JumpTold)
#include "hud2_impl.h"
#include "hud2_layout.h"
#include "hud2_sim.h"
#include "hud2_simfill.h"
#include "hud2_data.h"
#include "h2/h2_model.h" // (h2::EdgeAlert: the kind an alert is about, for the new renderer's fill)
#include "hud_bus.h"
#include "hudvis.h"
#include "npcicons.h"
#include "log.h"
#include "settings_bus.h"
#include "str.h"
#include "text.h"
#include "ui/ui.h"
#include "ui/uiopt.h"

#include <sstream>

// (ASCII only: the build reads the sources as cp1252, non-ASCII text goes in as \u escapes)
namespace hud2
{
using namespace hud2kit;
static const wchar_t kDot[] = L" \u00B7 ";
std::wstring Upper(std::wstring s) { return str::Upper(std::move(s)); }
static std::wstring Dist(float m)
{
    wchar_t b[32];
    if (m >= 1000)
        swprintf_s(b, L"%.1f km", m / 1000);
    else
        swprintf_s(b, L"%.0f m", m);
    return b;
}
// The range the game's own label reads (core\game\surfacerange.h: to the object's physical sphere, never under 0) from the one
// reader every range of the flight HUD reads (hudinfo::SurfaceRange); "" when it does not read (no number rather than another).
std::wstring RangeText(const surfacerange::Range& r) { return r.ok ? Dist(r.surface) : std::wstring(); }
static std::wstring SurfaceDist(u32 id)
{
    surfacerange::Range r;
    hudinfo::SurfaceRange(id, r);
    return RangeText(r);
}

void Ranges(Model& m, const threatmodel::Model& thr, std::vector<surfacerange::Range>& out)
{
    out.clear();
    auto read = [&](u32 id) {
        if (!id)
            return;
        for (const surfacerange::Range& r : out)
            if (r.id == id)
                return;
        surfacerange::Range r;
        hudinfo::SurfaceRange(id, r);
        out.push_back(r);
    };
    // the table: every object a range is printed or drawn for, each read once
    if (m.target)
        read(m.targetId);
    for (int i = 0; i < m.nThreats; ++i)
        read(m.threats[i].id);
    for (const threatmodel::Threat& t : thr.threats)
        if (t.ship && !t.missile)
            read(t.id);
    // the texts from it: the card and the row of one object print one number
    auto text = [](const surfacerange::Range* r) { return r ? RangeText(*r) : std::wstring(); };
    if (m.target && m.targetId)
        m.tDist = text(surfacerange::Find(out, m.targetId));
    surfacerange::Retext(out, m.threats, m.nThreats, [&](int i) { return m.threats[i].id; }, text);
}
static std::wstring Clock(float s)
{
    if (!(s >= 0 && s < 360000)) // (nor a time that is no number, or 100 hours: nothing to show)
        return L"";
    wchar_t b[32];
    const int t = static_cast<int>(std::ceil(s - 0.001f)); // up: 0:00 at the arrival, not half a second before it
    swprintf_s(b, L"%d:%02d", t / 60, t % 60);
    return b;
}
// The maneuver chip's time left (the ship's models: hudinfo::ArrivalEta, LaneRun::eta) as a countdown: one per HUD,
// keyed by the maneuver and its object (a new one starts afresh)
static eta::Countdown g_eta;
float g_etaSec = -1;
float g_etaRaw = -1;
static uint64_t EtaKey(int kind, u32 obj) { return (static_cast<uint64_t>(kind) << 32) | obj; }

// ---------------------------------------------------------------- the keyboard's keys (the K&M form's keycaps): core\game\gamekeys.h
static std::wstring KeyOf(int cmd) { return gamekeys::Of(cmd); }
static std::wstring AutopilotKey() { return gamekeys::Autopilot(); }

// The game's command of one of HUD 2's keyboard commands (hud2_simfill.h FLV_HUD2_KEY_CMDS: the list's names are fl::Cmd's); -1 None
static int GameCmd(KeyCmd c)
{
    switch (c)
    {
#define FLV_HUD2_KEY_CMD(c)                                                                                                    \
    case KeyCmd::c: return fl::c;
        FLV_HUD2_KEY_CMDS(FLV_HUD2_KEY_CMD)
#undef FLV_HUD2_KEY_CMD
    default: return -1;
    }
}

long long g_creditsTest = -1; // debug `hud2 credits <n>`: the ship panel's number (-1: the player's)

// A prompt for an action in the current form: the preset's button (pad), or the keymap's key (K&M). False when the
// action has no button / key: the prompt is not offered.
static bool MakePrompt(Prompt& p, presets::Action a, const wchar_t* label, bool dock = false, bool loot = false)
{
    p = Prompt();
    p.label = label ? label : L"";
    if (g_m.kbm)
    {
        if (a == presets::Action::Autopilot)
            p.key = AutopilotKey();
        else if (a == presets::Action::GoalPanel) // the goal panel's keyboard twin: Shift + the autopilot key (barbutton)
            p.key = L"SHIFT+" + AutopilotKey();
        else
        {
            const int cmd = GameCmd(KeyCmdOf(a, dock, loot)); // (hud2_simfill.h: the command an action sends)
            if (cmd >= 0)
                p.key = KeyOf(cmd);
        }
        return !p.key.empty();
    }
    return PadPrompt(p, a, g_ctx.table); // (hud2_simfill.h: the pad's form, shared with the design bench)
}

// The host of the prompts' one list (hud2_simfill.h SlowPrompts, AlertPromptAdd; the bench's made set runs the same with its
// own): the form's prompt, the keymap's key of a command by its id, the autopilot's key
struct PromptHooks
{
    bool Make(Prompt& p, presets::Action a, const wchar_t* label) { return MakePrompt(p, a, label); }
    std::wstring Key(KeyCmd c) { return KeyOf(GameCmd(c)); }
    std::wstring AutopilotKey() { return hud2::AutopilotKey(); }
};

static void AddCtx(presets::Action a, const wchar_t* label, bool dock = false, bool loot = false)
{
    if (g_m.nCtx >= 3 && LaneFull(g_m, CtxSide(a, label))) // (the line's three and HUD 2's lane's three: hud2_simfill.h)
        return;
    Prompt p;
    if (!MakePrompt(p, a, label, dock, loot))
        return;
    PushCtx(g_m, p, a, label); // (hud2_simfill.h)
}

bool PromptNames(int action, int cmd)
{
    Prompt did; // (what a prompt for it would show)
    if (cmd >= 0)
        did.key = KeyOf(cmd);
    else if (action < 0 || !PadPrompt(did, static_cast<presets::Action>(action), g_ctx.table))
        return false;
    return LaneNames(g_m, did); // (hud2_simfill.h)
}

// The torpedo row's prompt (hud2_simfill.h TorpedoRowPrompt: the made set's too)
static void TorpedoPrompt(Model& m, presets::Action a)
{
    PromptHooks h;
    TorpedoRowPrompt(m, h, a);
}

// The tractor's prompts in the right lane (CtxSide: what you use; they left the spot under the reticle ring on 31 Oct
// 2026, hud2_flight.md 6.7). The "the tractor prompts at the bottom of the screen [should] note the
// object's name and range. Also, it's not prompted anywhere that the A button also tractors something. Prompting should
// clarify which prompt does what (tractor specific, tractor all, etc)". So: [A] TRACTOR <item> . <range> - one item, the
// targeted loot in reach or, with no target, the nearest loot in reach (ContextAction; `aFree`: the state leaves A to
// the context; the keyboard's key tractors only a target). [X] TRACTOR
// ALL n - everything in reach; with one item in reach that A does not name, [X] names it. Focus: A's prompt only (its
// band shows LOOT n with X's glyph, hud2_presets.md 2.2). Within the line's three prompts and its one-prompt-per-button rule
// (combat's X-hold TURRET keeps the X: the round 3 critique). Once a frame: a second call with `aFree` false would add
// [X] naming the item [A] already names.
static std::wstring TractorItem(const std::wstring& name, const std::wstring& dist)
{
    return L"TRACTOR " + Upper(name) + L" " + static_cast<wchar_t>(0x00B7) + L" " + dist;
}

static void TractorCtx(bool aFree)
{
    std::wstring one;
    if (aFree)
    {
        if (g_m.target && g_m.tLootReach)
            one = TractorItem(g_m.tName, g_m.tDist);
        else if (!g_m.target && !g_m.kbm && g_m.loot > 0 && !g_m.lootName.empty())
            one = TractorItem(g_m.lootName, g_m.lootDist);
    }
    if (!one.empty())
        AddCtx(presets::Action::Context, one.c_str(), false, true);
    if (g_m.loot <= 0)
        return;
    std::wstring all;
    if (g_m.loot > 1)
        all = L"TRACTOR ALL " + std::to_wstring(g_m.loot);
    else if (one.empty() && !g_m.lootName.empty())
        all = TractorItem(g_m.lootName, g_m.lootDist);
    else if (one.empty())
        all = L"TRACTOR ALL";
    if (!all.empty())
        AddCtx(presets::Action::Tractor, all.c_str());
}

static const wchar_t* WaitReason() { return views::ApWaitReason(); }

// ---------------------------------------------------------------- the data
static float Bearing(const float pos[3], const fl::Kinematics& k)
{
    const float r[3] = {pos[0] - k.pos[0], pos[1] - k.pos[1], pos[2] - k.pos[2]};
    // columns of rot = the ship's right / up / back axes
    const float x = r[0] * k.rot[0] + r[1] * k.rot[3] + r[2] * k.rot[6];
    const float y = r[0] * k.rot[1] + r[1] * k.rot[4] + r[2] * k.rot[7];
    return atan2f(-y, x) * 180.0f / 3.14159265f;
}

static ai::Self g_self;
static bool g_haveSelf = false;
static fl::Kinematics g_kin;
static bool g_haveKin = false;
static Flying g_flying;
const Flying& FlyingNow() { return g_flying; }
static u32 g_hitSeq = 0;
static struct
{
    u32 seq = 0;
    double at = -1;
    bool side = false;
    float bearing = 0;
} g_report; // the game's last hit report as Fast saw it (for the reticle's facts)
u32 g_laneKey[2] = {}, g_laneFinal = 0; // the lane ride fallback (Slow)
std::vector<u32> g_laneRings, g_laneEnds[2];
static float g_move[3] = {}; // the ship's last 10 Hz step (server position)
static float g_posSpeed = 0; // the ship's speed from its server position (10 Hz; the lane ride)
u32 g_objSeq = 0xFFFFFFFF;
std::vector<u32> g_objRefs;
static u32 g_system = 0;
bool g_combat = false;
Prompt g_torpedoBind;
// the running maneuver's start distance (progress)
static int g_manKind = 0;
static u32 g_manObj = 0;
static float g_manD0 = 0;
// alerts' edges
static float g_prevShield = 1, g_prevHull = 1, g_prevFree = 1;
static int g_prevMissiles = 0;
double g_spaceSince = 0; // when the ship last entered space (a load, from space too, a launch): the alerts arm after it
double g_flightSince = 0; // when this flight began: a launch, a load (hud2_frame.h FlightWatch); a scene in it is no other one
static constexpr double kArmS = 1.5;
bool Letterboxed(); // (hud2.cpp)
// whether the flight is another than the one `of` was kept in (told once): what is kept over frames asks it, so none of it is taken for this flight's
static bool OtherFlight(double& of) { return std::exchange(of, g_flightSince) != g_flightSince; }

// A running card beside the ring stays when a new alert comes: the dangers are independent, and an alert fires once at its
// edge, so a replaced card never came back. The newest takes the top of its side's stack, the
// others go down a place (hud2_layout.h); the same alert again replaces its old card.
static bool KeepCard(const wchar_t* title)
{
    for (AlertCard& h : g_m.held)
        if (h.left > 0 && h.text == title)
            h.left = 0;
    if (g_m.held[0].left <= 0 && g_m.held[1].left > 0)
        g_m.held[0] = g_m.held[1], g_m.held[1].left = 0;
    if (g_m.alertLeft <= 0 || g_m.alert.empty() || !g_m.alertSide || g_m.alert == title)
        return false;
    if (g_m.held[0].left > 0)
        g_m.held[1] = g_m.held[0];
    AlertCard& h = g_m.held[0];
    h.text = g_m.alert, h.none = g_m.alertNone, h.col = g_m.alertCol, h.n = g_m.nAlertPrompts;
    h.left = g_m.alertLeft, h.side = g_m.alertSide, h.yNow = g_m.alertYNow;
    for (int i = 0; i < h.n && i < 2; ++i)
        h.prompts[i] = g_m.alertPrompts[i];
    return true;
}

// What each card is about, as its caller said (h2::EdgeAlert, for the new renderer's fill: h2_edgesfill.h): one row per
// card title an Alert call named with a kind, kept beside the model (whose layout the state file pins) - a card whose title
// no call named with a kind is -1, never guessed from its words
static std::vector<std::pair<std::wstring, int>> g_alertKinds;
static void KindSaid(const wchar_t* title, int kind)
{
    if (kind < 0)
        return;
    for (auto& k : g_alertKinds)
        if (k.first == title)
            return void(k.second = kind);
    g_alertKinds.push_back({title, kind});
}
static int KindOf(const std::wstring& title)
{
    for (const auto& k : g_alertKinds)
        if (k.first == title)
            return k.second;
    return -1;
}
void AlertKinds(int out[3])
{
    out[0] = g_m.alert.empty() ? -1 : KindOf(g_m.alert);
    for (int i = 0; i < 2; ++i)
        out[1 + i] = g_m.held[i].text.empty() ? -1 : KindOf(g_m.held[i].text);
}

void Alert(const wchar_t* title, u32 col, int side, int kind)
{
    if (!uiopt::Get().hudAlerts)
        return;
    const bool kept = KeepCard(title);
    KindSaid(title, kind);
    g_m.alert = title, g_m.alertCol = col, g_m.alertLeft = 3.0f, g_m.nAlertPrompts = 0, g_m.alertNone.clear();
    if (!kept)
        g_m.alertSlots = 0; // (a kept card still names its slots)
    g_m.alertSide = side, g_m.alertYNow = -1;
}

// The maneuver lock's answer (0.2.1; a player report: in M01 the mission's Act_LockManeuvers made B / free flight do
// nothing, which read as a malfunction): the card in the warning amber, glyph-free, 2.5 s - not gated by hud_alerts,
// since it answers the player's own press
bool LockNotice()
{
    if (!Active())
        return false;
    KeepCard(L"LOCKED BY THE MISSION");
    KindSaid(L"LOCKED BY THE MISSION", h2::kAlertLocked);
    g_m.alert = L"LOCKED BY THE MISSION", g_m.alertCol = kWarn, g_m.alertLeft = 2.5f, g_m.nAlertPrompts = 0;
    g_m.alertNone.clear(), g_m.alertSlots = 0, g_m.alertSide = 0;
    return true;
}

// The alert's answer when it is used up or not fitted: an amber word in the card instead of a glyph (the round 3
// critique: every alert carries its answer or says there is none)
void AlertNone(const wchar_t* s)
{
    if (g_m.nAlertPrompts == 0 && g_m.alertNone.empty())
        g_m.alertNone = s;
}
// What each card's answer does, by its word (kept beside the model like the cards' kinds above)
static std::vector<std::pair<std::wstring, presets::Action>> g_alertActs;
void AlertPrompt(presets::Action a, const wchar_t* label)
{
    PromptHooks h;
    if (!AlertPromptAdd(g_m, h, a, label)) // (hud2_simfill.h: at most two, the bench's made set's too)
        return;
    for (auto& k : g_alertActs)
        if (k.first == label)
            return void(k.second = a);
    g_alertActs.push_back({label, a});
}
// The standing cards' answers for the device and the bindings of this frame: a card comes once, at its edge, and stands for
// seconds - its button as made then was still the keyboard's after the player took the controller (10 Dec). One with no
// button on this device keeps its word and shows none
static void AlertPromptsNow(Model& m)
{
    auto now = [](Prompt* p, int n) {
        for (int i = 0; i < n && i < 2; ++i)
            for (const auto& k : g_alertActs)
                if (k.first == p[i].label)
                {
                    const std::wstring label = p[i].label; // (MakePrompt starts the prompt afresh)
                    MakePrompt(p[i], k.second, label.c_str());
                    break;
                }
    };
    now(m.alertPrompts, m.nAlertPrompts);
    for (AlertCard& h : m.held)
        now(h.prompts, h.n);
}

// The game's "Tractor Failure" with its reason in the game's own words (GitHub issue 33): no text, no card, and the subtitles' line stays as it was.
bool AlertTractor(int reason)
{
    const std::wstring why = tractorfail::Shout(text::Ids(tractorfail::TextIds(reason)));
    if (why.empty())
        return false;
    Alert(L"TRACTOR FAILURE", kChrome, 0, h2::kAlertTractor);
    AlertNone(why.c_str());
    return true;
}
// A refusal since the last look: one compare in the slow pass while there is none.
static void TractorCard()
{
    static u32 seen = 0;
    const HudBus* bus = g_host->GetHudBus ? g_host->GetHudBus() : nullptr;
    if (!bus || !bus->ReadTractorFail)
        return;
    int reason = 0;
    u32 age = 0;
    const u32 serial = bus->ReadTractorFail(&reason, &age);
    if (serial == seen)
        return;
    seen = serial;
    if (tractorfail::Fresh(age))
        AlertTractor(reason);
}

// The target on the screen. Again at the draw (RenderUnderHud): from the frame's start the caret trailed the ship by about a frame (motion p2l).
// Off the screen (or behind the camera): the point's screen bearing by the camera WorldToScreen projects with.
static bool OffBearing(const float world[3], float& deg)
{
    fl::CameraView cam;
    return fl::ReadCamera(cam) && indicators::Bearing(cam.rot, cam.pos, cam.sx, cam.sy, world, deg);
}

// The game's waypoint marks (Model::wMarks), by the same projection as the target's, once a frame: at the draw, the marks'
// one reader (h2_gamefill.h, h2_reads.cpp SenseReads). A record on a bare point has no object (id 0), but the game makes and
// targets one for it: the HUD's waypoint object (space::ReadWaypointObject); the record it stands for carries its id. THE
// place that says which objects are waypoints (wMarks ids) and that the target is one (tWaypoint: h2::Target::waypoint).
void ProjectWaypoints(Model& m)
{
    const float W = static_cast<float>(fl::ScreenWidth()), Hs = static_cast<float>(fl::ScreenHeight());
    indicators::Mark recs[2];
    bool on[2] = {};
    for (int i = 0; i < 2; ++i)
        on[i] = indicators::ReadWay(i, recs[i]);
    space::WaypointObject wo; // (read only with a record standing: nothing to name otherwise)
    const bool haveWo = (on[0] || on[1]) && space::ReadWaypointObject(wo);
    m.tWaypoint = false;
    for (int i = 0; i < 2; ++i)
    {
        Model::WayMark& w = m.wMarks[i];
        w = Model::WayMark();
        if (!on[i])
            continue;
        const indicators::Mark& rec = recs[i];
        // (the object's id for a record on a bare point only: a record on an object keeps that object's)
        w.on = true, w.id = rec.id ? rec.id : haveWo && wo.record == i ? wo.id : 0;
        m.tWaypoint = m.tWaypoint || (m.target && w.id && w.id == m.targetId); // (the target is also a waypoint: once, here)
        float s[3] = {};
        if (fl::WorldToScreen(rec.world, s))
            w.x = s[0], w.y = s[1], w.onScreen = s[0] >= 0 && s[0] <= W && s[1] >= 0 && s[1] <= Hs;
        if (!w.onScreen)
            w.angOk = OffBearing(rec.world, w.ang);
    }
}

void ProjectTarget(Model& m)
{
    float c[3] = {}, radius = 0, s[3] = {}, e[3] = {}, rot[9] = {};
    m.tMark.onScreen = false;
    m.tMark.ang = 0, m.tMark.angOk = false;
    const bool body = m.target && space::TargetBody(c, radius);
    if (body && !fl::WorldToScreen(c, s))
        m.tMark.angOk = OffBearing(c, m.tMark.ang); // (behind the camera: the place stays the last one, as before)
    else if (body)
    {
        const float W = static_cast<float>(fl::ScreenWidth()), Hs = static_cast<float>(fl::ScreenHeight());
        m.tMark.x = s[0], m.tMark.y = s[1], m.tMark.onScreen = s[0] >= 0 && s[0] <= W && s[1] >= 0 && s[1] <= Hs;
        m.tMark.r = 0;
        if (fl::FlightScreenAxes(rot))
        {
            const float edge[3] = {c[0] + rot[0] * radius, c[1] + rot[3] * radius, c[2] + rot[6] * radius};
            if (fl::WorldToScreen(edge, e))
                m.tMark.r = sqrtf((e[0] - s[0]) * (e[0] - s[0]) + (e[1] - s[1]) * (e[1] - s[1]));
        }
        if (!m.tMark.onScreen)
            m.tMark.angOk = OffBearing(c, m.tMark.ang);
    }
}

void Fast(float dt)
{
    Model& m = g_m;
    g_haveSelf = ai::ReadSelf(g_self);
    m.hull = g_haveSelf ? g_self.hull : -1;
    m.shield = g_haveSelf ? g_self.shield : -1;
    m.power = g_haveSelf ? g_self.power : -1;
    g_haveKin = fl::PlayerKinematics(g_kin);
    // the target's place on the screen, per frame: 10 Hz is too slow for a mark on a moving ship (docs\research\target-info-display.md 3.3)
    ProjectTarget(m);
    m.speed = g_m.man && g_m.manName == L"TRADE LANE" ? g_posSpeed : 0;
    m.speed = g_haveKin ? std::max(m.speed, sqrtf(g_kin.vel[0] * g_kin.vel[0] + g_kin.vel[1] * g_kin.vel[1] + g_kin.vel[2] * g_kin.vel[2])) : m.speed;
    flight::Model fm;
    m.cruise = 0;
    const bool flies = flight::ReadModel(fm);
    g_flying = Flying();
    if (flies && fm.engine.ok() && fm.engine.top() > 1)
        g_flying.pace = m.speed / fm.engine.top();
    if (g_haveKin && flies)
    {
        // (the parts of its turning and of its speed that are not along the nose, the orientation's third column)
        auto across = [&](const float (&v)[3]) {
            const float n[3] = {g_kin.rot[2], g_kin.rot[5], g_kin.rot[8]}, along = v[0] * n[0] + v[1] * n[1] + v[2] * n[2];
            return sqrtf(std::max(0.0f, v[0] * v[0] + v[1] * v[1] + v[2] * v[2] - along * along));
        };
        if (fm.turnRate > 0)
            g_flying.turn = across(g_kin.angVel) / fm.turnRate;
        if (g_flying.pace >= 0)
            g_flying.slide = across(g_kin.vel) / fm.engine.top();
    }
    if (flies && fm.cruiseEngaged)
    {
        const bool charging = fm.cruiseChargeTime > 0 && fm.cruiseChargeElapsed < fm.cruiseChargeTime;
        m.cruise = charging ? 1 : 2;
        m.charge = charging ? fm.cruiseChargeElapsed / fm.cruiseChargeTime : 1;
        m.chargeLeft = std::max(0.0f, fm.cruiseChargeTime - fm.cruiseChargeElapsed);
    }
    m.burner = hudinfo::AfterburnerOn();
    m.boost = hudinfo::ThrustGauge();
    m.cruiseWait = hudinfo::CruiseDisruptLeft();
    m.kill = hudinfo::EngineKilled();
    m.throttle = fl::GetThrottle();
    m.reverse = m.throttle < -0.01f;
    // a hit's side (the game's own damage indicator input, host v12) - only for real damage: the indicator's inputs also
    // come in a jump's tunnel and from contacts that cost nothing (the round 4 critique: the flash showed in the
    // tunnel). A hit report flashes when the hull or the shield fell within 0.5 s of it (either order), never while
    // the letterbox is up.
    {
        static float lastHull = -1, lastShield = -1;
        static double damageAt = -10, pendingAt = -10;
        static float pendingAng = 0;
        static u32 rejected = 0;
        const double now = flclock::WallSec();
        if ((lastHull >= 0 && m.hull >= 0 && m.hull < lastHull - 1e-5f) ||
            (lastShield >= 0 && m.shield >= 0 && m.shield < lastShield - 1e-5f))
            damageAt = now;
        lastHull = m.hull, lastShield = m.shield;
        const bool cine = exe::LetterboxAmount.ok() && Mem<float>(exe::LetterboxAmount) > 0.0f;
        float hp[3];
        u32 kind = 0, tick = 0;
        const u32 seq = HostPlayerHit(hp, &kind, &tick);
        if (seq && seq != g_hitSeq)
        {
            // (the reticle's facts take every report raw, with its side: reticle_rules.h pairs them with the falls)
            g_report.seq = seq, g_report.at = now, g_report.side = g_haveKin;
            g_report.bearing = g_haveKin ? Bearing(hp, g_kin) : 0;
            if (g_hitSeq && g_haveKin && !cine)
                pendingAng = Bearing(hp, g_kin), pendingAt = now;
            else if (g_hitSeq && cine && rejected++ < 5)
                Log("hud2: hit report kind %u in the letterbox: no flash", kind);
            g_hitSeq = seq;
        }
        if (now - pendingAt < 0.5 && fabs(damageAt - pendingAt) < 0.5 && !cine)
            m.hitAng = pendingAng, m.hitAge = 0, pendingAt = -10;
        else if (now - pendingAt >= 0.5 && pendingAt > 0 && rejected++ < 5)
            Log("hud2: hit report without damage (kind %u): no flash", kind), pendingAt = -10;
        else if (m.hitAge >= 0)
            m.hitAge = m.hitAge + dt > 1 ? -1 : m.hitAge + dt;
    }
    if (m.alertLeft > 0)
        m.alertLeft -= dt;
    for (AlertCard& h : m.held)
        if (h.left > 0)
            h.left -= dt;
    if (m.placeLeft > 0)
        m.placeLeft -= dt;
    // the dock reply for the readers (hudinfo::Docking's queue)
    u32 ship = 0, rk = 0, resp = 0;
    const u32 dseq = HostDockReply(&ship, &rk, &resp);
    hudinfo::SetDockReply(dseq, rk, resp);
}

// The place line: what the game's own arrival line (NN_ArrivalText, hidden while HUD 2 shows: hudvis::SetHideArrival)
// says, in the nav. The game shows a line at a system arrival / a launch ("New York System, Liberty Space.": the house
// from the game's own table, hudinfo::ArrivalLine) and, with HDE's Zone.dll (Jason Hood's plugin, "Entered %Zv1." /
// "Left %Zv1.", typed through the same control), at every named zone's edge. HUD 2 shows each line 5 s (+ a 1 s fade).
// The events are HUD 2's own readings (the game's control is reused for a line that comes while another runs and keeps
// no readable text): the system line once the ship is in a new system (a jump's arrival, a load, a launch) and the jump
// chip has gone; a zone edge from the 10 Hz zone reading, not within 3 s of a system change (the zone of the system left
// still read for a moment and showed as "Left the Pittsburgh Debris Field" at a New York arrival).
static void Place(Model& m, bool jumping)
{
    static std::wstring zoneWas;
    static double sysAt = -1; // the system changed then: its line is due
    static double sysChangedAt = -10;
    static double flight = -1;
    static HMODULE zoneDll = nullptr;
    static DWORD zoneDllAt = 0;
    const double now = flclock::WallSec();
    if (!zoneDll && GetTickCount() - zoneDllAt > 5000)
        zoneDllAt = GetTickCount(), zoneDll = GetModuleHandleA("Zone.dll");
    const u32 sys = fl::PlayerSystem();
    const std::wstring zone = Upper(hudinfo::ZoneName());
    auto the = [](const std::wstring& z) { return z.compare(0, 4, L"THE ") == 0 ? z : L"THE " + z; };
    if (OtherFlight(flight)) // (the zone it was in, a line still up: the last flight's)
        zoneWas = zone, sysChangedAt = now, m.placeLeft = 0;
    if (sys != g_system)
    {
        g_system = sys, zoneWas = zone, sysChangedAt = now;
        sysAt = sys ? now : -1;
    }
    else if (zone != zoneWas)
    {
        if (zoneDll && now - sysChangedAt > 3.0 && (!zone.empty() || !zoneWas.empty()))
        {
            m.place = !zone.empty() ? L"ENTERED " + the(zone) + L"." : L"LEFT " + the(zoneWas) + L".";
            m.placeLeft = 5;
        }
        zoneWas = zone;
    }
    if (sysAt >= 0 && (!jumping || now - sysAt > 15))
    {
        const std::wstring line = Upper(hudinfo::ArrivalLine());
        if (!line.empty())
            m.place = line, m.placeLeft = 5;
        sysAt = -1;
    }
    // The standing line under the headline (the mock-up's "NEW YORK - LIBERTY SPACE" with a middle dot; the round 3 critique: no system /
    // zone line): the system and the named zone the ship is in, else the house - both from the game's own arrival line
    // ("New York System, Liberty Space.": the system part without its " System" word, the house without the stop), the
    // system's display name when that line has no comma.
    static std::wstring lineWas, sysShort, house;
    const std::wstring line = jumping ? lineWas : hudinfo::ArrivalLine();
    if (line != lineWas || sysShort.empty())
    {
        lineWas = line;
        const size_t comma = line.find(L", ");
        sysShort = comma == std::wstring::npos ? hudinfo::SystemName() : line.substr(0, comma);
        house = comma == std::wstring::npos ? L"" : line.substr(comma + 2);
        while (!house.empty() && (house.back() == L'.' || house.back() == L' '))
            house.pop_back();
        sysShort = systemname::Short(sysShort);
        while (!sysShort.empty() && sysShort.back() == L'.')
            sysShort.pop_back();
    }
    m.where = Upper(sysShort);
    const std::wstring second = !zone.empty() ? zone : Upper(house);
    if (!m.where.empty() && !second.empty())
        m.where += kDot + second;
}

// The D-pad slots the alerts light (Slow, 10 Hz): nanobots with a critical hull, batteries with a failing shield,
// countermeasures with missiles homing; and every slot the alert card names while the card shows. A lit slot whose
// answer is used up (0) or not fitted (-1) lights amber; a used-up slot stays lit amber while it is empty.
static void LightSlots(Model& m, bool shieldLow)
{
    const int counts[4] = {m.nano, m.batt, m.cm, m.mines};
    const bool cond[4] = {m.hull >= 0 && m.hull <= 0.25f, shieldLow, m.missiles > 0, false};
    static const u32 kMeaning[4] = {kFriend, kShield, kHostile, kChrome};
    const bool card = (m.alertLeft > 0 && !m.alert.empty()) || m.held[0].left > 0 || m.held[1].left > 0;
    for (int i = 0; i < 4; ++i)
    {
        const bool named = cond[i] || (card && (m.alertSlots & (1 << i)));
        m.hot[i] = named || counts[i] == 0;
        m.hotCol[i] = counts[i] > 0 ? kMeaning[i] : kWarn;
    }
}

// The flight notice's credits watch (hud2_notice.h CashWatch): read in Slow, forgotten out of the flight.
static hud2notice::CashWatch g_cashWatch;
void NoticeForget() { g_cashWatch.Forget(); }
static bool g_lootPrimed = false; // (the loot's: below)
void NoticeGameLoad()
{
    g_cashWatch.Forget();
    g_lootPrimed = false; // (a record the last game left unread is not this one's)
}

// The flight notice's loot (GitHub issue 69): the game tells its client each item a ship's tractor took into the hold
// (the HUD bus's loot records, core\host\events.cpp; docs\game\hud.md "Loot into the hold") - nothing else sends it,
// so a purchase, a mount, a mission's cargo or a load never shows. The record names the loot object, which has left the
// contacts by then: its kind and name come from the loot this pass saw last (g_lootSeen, refilled from the contacts
// every pass, names kept by id so each is asked once).
struct LootSeen
{
    u32 id, good;
    std::wstring name;
};
static std::vector<LootSeen> g_lootSeen;
static u32 g_lootSerial = 0;   // the last loot record read
// g_lootPrimed (above): the first look takes the newest as read - what came before this logic ran, or before a load, is not news
static void NoteLootIn(Model& m, const std::vector<space::Contact>& all)
{
    const HudBus* bus = g_host->GetHudBus ? g_host->GetHudBus() : nullptr;
    if (bus && bus->LootSerial && bus->ReadLoot)
    {
        const u32 newest = bus->LootSerial(), me = space::PlayerShipId();
        if (!g_lootPrimed)
            g_lootSerial = newest, g_lootPrimed = true;
        if (newest - g_lootSerial > kHudLootKept) // (more than the bus keeps: the older ones are gone)
            g_lootSerial = newest - kHudLootKept;
        for (u32 s = g_lootSerial + 1; s <= newest; ++s)
        {
            HudLoot r = {};
            if (!bus->ReadLoot(s, &r) || !me || r.ship != me || !r.units)
                continue;
            const LootSeen* seen = nullptr;
            for (const LootSeen& l : g_lootSeen)
                if (l.id == r.loot)
                    seen = &l;
            // did this take bring the good to its limit (GitHub issue 87)? The server sends the hold's change before this
            // record and the client applies it as it comes (docs\game\hud.md "Loot into the hold"), so the room read
            // now is the room after the take: none left for one more unit = FULL (ai::CargoRoom, the game's own answer)
            int room = -1;
            const bool known = seen && ai::CargoRoom(seen->good, room);
            const bool full = hud2notice::AtLimit(known, room);
            m.notice.Add(seen ? seen->good : 0, seen ? seen->name : std::wstring(), static_cast<int>(r.units), full);
            Log("hud2: notice LOOT %ls x%u (loot %u, good %u) room=%d known=%d full=%d", seen ? seen->name.c_str() : L"?",
                r.units, r.loot, seen ? seen->good : 0, room, known ? 1 : 0, full ? 1 : 0);
        }
        g_lootSerial = newest;
    }
    // this pass's loot, for the next records
    std::vector<LootSeen> now;
    for (const space::Contact& c : all)
        if (c.type & space::kLoot)
        {
            LootSeen l = {c.id, c.lootGood, {}};
            for (const LootSeen& o : g_lootSeen)
                if (o.id == c.id)
                    l.name = o.name;
            if (l.name.empty())
            {
                l.name = hudinfo::DisplayName(c.id);
                if (l.name.empty())
                    l.name = text::Ids(c.nameIds);
                l.name = Upper(l.name);
            }
            now.push_back(std::move(l));
        }
    g_lootSeen.swap(now);
}

static u32 g_tailShip = 0; // (Slow's, with Model::tailAng: one answer to which ship)
u32 TailShip() { return g_tailShip; }
static u32 g_protectShip = 0; // (Slow's, with Model::protect)
u32 ProtectShip() { return g_protectShip; }

void Slow()
{
    Model& m = g_m;
    const uiopt::UiOptions& o = uiopt::Get();
    const std::vector<space::Contact> all = space::Contacts();
    NoteLootIn(m, all);
    const u32 tid = fl::TargetId();
    // ---- the target
    m.target = false;
    if (!tid) // (the card's texts were kept: `hud2 state` showed the last target's name with target=0 after a load)
        m.tName.clear();
    m.targetId = tid;
    bool tDock = false, tLoot = false, tHostile = false;
    u32 tType = 0;
    float lootRange = g_haveSelf ? g_self.tractorRange : 0;
    int loot = 0;
    bool hostileNear = false;
    m.nThreats = 0;
    m.enemies = 0, m.tLootReach = false;
    m.lootName.clear(), m.lootDist.clear();
    float nearestLoot = 0;
    for (const space::Contact& c : all)
    {
        const bool hostile = c.ship && c.attitudeAsked && attitude::Hostile(c.attitude);
        if (hostile && c.distance < 4000 && (c.targetsPlayer || c.distance < 2000))
            hostileNear = true;
        if (aim::NearbyEnemy(c))
            ++m.enemies;
        // (loot the hold cannot take - CShip::get_space_for_cargo_type 0 - is not offered: nothing would come in)
        if ((c.type & space::kLoot) && lootRange > 0 && c.distance <= lootRange && c.lootFits != 0)
        {
            ++loot;
            if (c.id == tid)
                m.tLootReach = true;
            if (m.lootName.empty() || c.distance < nearestLoot)
            {
                nearestLoot = c.distance;
                m.lootName = hudinfo::DisplayName(c.id);
                if (m.lootName.empty())
                    m.lootName = text::Ids(c.nameIds);
                m.lootDist = Dist(c.distance);
            }
        }
        if (!tid || c.id != tid)
            continue;
        m.target = true;
        tType = c.type;
        tDock = c.dock || (c.type & (space::kTradelaneRing | space::kJumpGate | space::kJumpHole | space::kDockingRing));
        tLoot = (c.type & space::kLoot) != 0;
        float att = c.attitude;
        bool known = c.attitudeAsked;
        if (!c.ship)
            known = space::AttitudeToPlayer(c.id, att);
        tHostile = known && attitude::Hostile(att);
        m.tCol = !known ? kNeutral : tHostile ? kHostile : attitude::Friendly(att) ? kFriend : kNeutral;
        m.tAtt = !known ? L"NEUTRAL" : tHostile ? L"HOSTILE" : attitude::Friendly(att) ? L"FRIENDLY" : L"NEUTRAL";
        // the name exactly as the game's target panel shows it: an unvisited gate is "Unknown Jump Gate" (no knowledge leak)
        m.tName = hudinfo::DisplayName(c.id);
        if (m.tName.empty() && !c.ship)
            m.tName = text::Ids(c.nameIds);
        m.tDist = SurfaceDist(c.id);
        // (another player's ship too: the game's own 3D target label reads "Navy - FLvibedTester", its affiliation)
        m.tFaction = hudinfo::FactionName(c.id);
        m.tClass = hudinfo::ClassName(c.id);
        if (m.tClass.empty())
            m.tClass = c.ship ? L"SHIP"
                       : (c.type & space::kPlanet)         ? L"PLANET"
                       : (c.type & space::kTradelaneRing)  ? L"TRADE LANE"
                       : (c.type & space::kJumpGate)       ? L"JUMP GATE"
                       : (c.type & space::kJumpHole)       ? L"JUMP HOLE"
                       : (c.type & space::kLoot)           ? L"LOOT"
                       : (c.type & (space::kStation | space::kDockingRing)) ? L"STATION"
                                                            : L"";
        m.tLevel = c.ship ? hudinfo::Level(c.id) : -1;
        m.tViewOk = c.ship || (c.type & (space::kStation | space::kDockingRing | space::kPlanet | space::kJumpGate |
                                         space::kJumpHole)) != 0;
        // (its bars by the one rule, which the target list's rows read too)
        const Bars bars = BarsOf(c);
        m.tHull = bars.hull;
        m.tShield = bars.shield;
        m.tBars = bars.shown;
        // a ship: its class icon, never the Enemy chevron (GitHub 85: hostility is the colour); its own outline and the
        // pilot's rank (an NPC's: another player's ship has neither)
        m.tArch = c.ship && !c.player ? c.arch : 0;
        npcicons::ShownName(m.tArch, m.tName); // (the test verb's name fixture; nothing without one)
        m.tRank = c.ship && !c.player ? npcicons::Rank(m.tName, &m.tRankLen) : 0;
        if (!m.tRank)
            m.tRankLen = 0;
        // ONE rule says what an object is, by its type bits: ThingOf (hud2_data.h). The game's icon here and in the contact list
        // (hud2_click.cpp FillList) goes by it, IconOfThing, and so does a row of the new target list (h2_reads.cpp RowOf: its own
        // outline, or the mark of its kind). What only the game's icons tell apart stands in IconOfThing alone: a station has
        // the station's, any other solar that is none of the rest (a wreck, a satellite, a weapons platform) the waypoint's.
        m.tIcon = c.ship ? npcicons::ClassIcon(m.tClass) : IconOfThing(c);
    }
    if (!m.target)
        m.targetId = 0;
    g_combat = tHostile || hostileNear;
    m.fight = g_combat;
    m.loot = loot; // (was the game's own count, hudinfo::LootInReach: it counts what the hold cannot take)
    m.filter = ListHeadWord(m); // (hud2_impl.h; the contact list mode's fill below sets the same)
    {
        PromptHooks h; // (every prompt of the bindings this pass writes, one list with the bench's made set: hud2_simfill.h)
        SlowPrompts(m, h);
    }
    // the contact list mode replaces the threats (hud2_click.cpp): the keyboard form's header click, or the pad's action
    // wheel (CONTACT FILTER, CycleListFilter below); out of combat no threat rows
    m.listMax = static_cast<int>(std::size(m.threats)); // (the drawn list cuts its own: ListPage)
    if (!FillList(m, all, tid) && m.kbm && !g_combat)
        m.nThreats = 0;

    // ---- the ship panel
    m.nEscorts = 0;
    hudinfo::Formation form;
    const u32 me = space::PlayerShipId();
    // The escorts by call sign in a fight / formation (else the hold and credits): the formation's members first, then
    // the friendly ships the mission marks or names in its objective (a convoy, a wingman), then in a fight the
    // friendly ships fighting beside the player (nearest, within 3 km) - each tier by distance, three rows.
    u32 mission[32];
    const int nMission = std::max(0, views::ApMissionObjects(mission, 32, all));
    auto friendly = [](const space::Contact& c)
    { return c.ship && c.attitudeAsked && attitude::Friendly(c.attitude); };
    auto addEscort = [&](const space::Contact& c)
    {
        for (int i = 0; i < m.nEscorts; ++i)
            if (m.escortIds[i] == c.id)
                return;
        if (m.nEscorts < 3 && c.id != me)
            m.escortIds[m.nEscorts] = c.id,
            m.escorts[m.nEscorts++] = {hudinfo::DisplayName(c.id), std::max(0.0f, c.health)};
    };
    const bool haveForm = hudinfo::PlayerFormation(form);
    {
        static std::vector<const space::Contact*> byDist;
        byDist.clear();
        for (const space::Contact& c : all)
            if (c.ship && c.id != me)
                byDist.push_back(&c);
        std::sort(byDist.begin(), byDist.end(), [](const space::Contact* a, const space::Contact* b) { return a->distance < b->distance; });
        if (haveForm)
            for (const space::Contact* c : byDist)
                if (std::find(form.members.begin(), form.members.end(), c->id) != form.members.end())
                    addEscort(*c);
        if (g_combat || form.leader)
        {
            for (const space::Contact* c : byDist)
                if (friendly(*c) && std::find(mission, mission + nMission, c->id) != mission + nMission)
                    addEscort(*c);
            if (g_combat)
                for (const space::Contact* c : byDist)
                    if (friendly(*c) && c->distance < 3000)
                        addEscort(*c);
        }
    }
    if (!g_combat && !form.leader)
        m.nEscorts = 0;
    if (g_haveSelf && g_self.holdSize > 0 && g_self.holdFree >= 0)
        m.holdUsed = static_cast<int>(g_self.holdSize - g_self.holdFree + 0.5f), m.holdCap = static_cast<int>(g_self.holdSize + 0.5f);
    else
        m.holdUsed = -1;
    m.credits = g_creditsTest >= 0 ? g_creditsTest : hudinfo::Credits();
    // the flight notice's payout (GitHub issue 70): a rise of the balance in flight - a mission's reward, the only money
    // that comes in space (purchases, repairs and sales are docked, where the watch forgets: NoticeForget). Armed with the
    // alerts, 1.5 s after entering space, by a launch or a load (one from space into space too): a load's
    // first reads are not a payout.
    {
        const long long rise = g_cashWatch.Step(g_creditsTest >= 0 ? -1 : m.credits,
                                                flclock::WallSec() - g_spaceSince >= kArmS);
        if (rise > 0)
        {
            m.notice.Credit(m.credits, rise);
            Log("hud2: notice CREDITS %lld (+%lld)", m.credits, rise);
        }
    }
    m.shipName =g_haveSelf ? shipname::Name(g_self.shipArch) : L"";
    m.shipClass = me ? hudinfo::ClassName(me) : L"";

    // ---- the loadout
    m.nano = g_haveSelf ? g_self.nanobots : -1;
    m.batt = g_haveSelf ? g_self.batteries : -1;
    m.cm = space::PlayerCountermeasures();
    m.mines = space::PlayerMines();
    m.nGroups = 0;
    // the torpedo hardpoints' launcher has a row of its own and is not one of the missiles: its rounds were added to the
    // launcher's count under the missile's name (GitHub issue 5). Those hardpoints also take cruise
    // disruptors: a torpedo wins the row, a disruptor shows when alone; the pad's hold fires either (HoldTorpedoSlot), the
    // keyboard has a key for each
    m.torpedo.clear();
    m.torpedoAmmo = -1;
    bool torpedoIsRound = false;
    // (its key is told with its launcher shot off too - the weapons box keeps that row, h2::Weapons::gone - as the last one's)
    static bool disruptorAlone = false;
    for (const space::Weapon& w : space::PlayerWeapons())
    {
        if (!w.homing || _strnicmp(w.hardpoint, "HpTorpedo", 9) != 0 || (torpedoIsRound && w.cruiseDisruptor))
            continue;
        if (!w.cruiseDisruptor && !torpedoIsRound)
            m.torpedo.clear(), m.torpedoAmmo = -1, torpedoIsRound = true;
        if (m.torpedo.empty())
        {
            m.torpedo = Upper(hudinfo::EquipName(w.ammoArch));
            if (m.torpedo.empty())
                m.torpedo = w.cruiseDisruptor ? L"CRUISE DISRUPTOR" : L"TORPEDOES";
        }
        m.torpedoAmmo = std::max(0, m.torpedoAmmo) + std::max(0, w.ammo);
    }
    if (!m.torpedo.empty())
        disruptorAlone = !torpedoIsRound;
    const presets::Action torpedoKey = disruptorAlone && m.kbm ? presets::Action::CruiseDisruptor : presets::Action::Torpedo;
    MakePrompt(g_torpedoBind, torpedoKey, nullptr);
    if (!m.torpedo.empty())
        TorpedoPrompt(m, torpedoKey);
    // the lines above the launcher row (three): the torpedo row takes one
    const int groupRows = m.torpedo.empty() ? 3 : 2;
    const std::vector<hudinfo::WeaponInfo> wi = hudinfo::Weapons();
    // a row's guns: each kind once in mount order, identical guns as one entry with their count ("Justice Mk I \u00D72";
    // fix-text 25 Oct 2026: the vanilla run showed one "Justice Mk I" for two, and the old de-duplication by substring
    // also swallowed a "Mk I" into a row holding a "Mk II")
    using Guns = std::vector<std::pair<std::wstring, int>>;
    auto addName = [](Guns& v, const std::wstring& n)
    {
        if (n.empty())
            return;
        for (auto& e : v)
            if (e.first == n)
            {
                ++e.second;
                return;
            }
        v.push_back({n, 1});
    };
    auto joined = [](const Guns& v)
    {
        std::wstring s;
        for (const auto& e : v)
        {
            s += (s.empty() ? L"" : L"  \u00B7  ") + e.first; // (the separator the weapon rows wrap at)
            if (e.second > 1)
                s += L" \u00D7" + std::to_wstring(e.second);
        }
        return s;
    };
    bool anyGroups = false;
    for (const hudinfo::WeaponInfo& w : wi)
        anyGroups |= !w.launcher && w.groups != 0;
    m.launcher.clear();
    m.ammo = -1;
    m.realGroups = anyGroups;
    m.ungrouped.clear();
    const int ag = hudinfo::ActiveWeaponGroup();
    const int activeNum = ag > 0 ? ag : g_ctx.weaponGroup;
    if (anyGroups)
    {
        // the player has guns in groups: a row per group that has guns (its own number; no "-" placeholder rows - the
        // round 3 critique), the active group's row kept when more than three have guns; the guns in no group in a
        // dimmed row under them (no "(no group)" label: they fire as the game toggles them)
        std::wstring names[6];
        for (int g = 0; g < 6; ++g)
        {
            Guns row;
            for (const hudinfo::WeaponInfo& w : wi)
                if (!w.launcher && (w.groups & (1u << g)))
                    addName(row, w.name.empty() ? std::wstring(L"GUN") : w.name);
            names[g] = joined(row);
        }
        int nums[6], n = 0;
        for (int g = 0; g < 6; ++g)
            if (!names[g].empty())
                nums[n++] = g + 1;
        bool activeIn = false;
        for (int i = 0; i < n && i < groupRows; ++i)
            activeIn |= nums[i] == activeNum;
        if (n > groupRows && !activeIn && activeNum >= 1 && activeNum <= 6 && !names[activeNum - 1].empty())
            nums[groupRows - 1] = activeNum;
        m.nGroups = std::min(n, groupRows);
        for (int i = 0; i < m.nGroups; ++i)
            m.groups[i] = names[nums[i] - 1], m.groupNum[i] = nums[i];
        Guns loose;
        for (const hudinfo::WeaponInfo& w : wi)
            if (!w.launcher && w.groups == 0)
                addName(loose, w.name.empty() ? std::wstring(L"GUN") : w.name);
        m.ungrouped = joined(loose);
        if (m.nGroups >= groupRows)
            m.ungrouped.clear(); // three rows are all the panel holds (the guns in no group are rarer than a third group)
    }
    // the guns and launchers as the game mounts them (names from hudinfo when it has them)
    Guns guns;
    int nGuns = 0;
    for (const space::Weapon& w : space::PlayerWeapons())
    {
        if (w.homing)
        {
            if (_strnicmp(w.hardpoint, "HpTorpedo", 9) == 0)
                continue; // (the torpedo row above)
            if (w.ammo >= 0)
                m.ammo = std::max(0, m.ammo) + w.ammo;
            if (m.launcher.empty())
            {
                m.launcher = Upper(hudinfo::EquipName(w.ammoArch));
                if (m.launcher.empty())
                    m.launcher = L"MISSILES";
            }
        }
        else
        {
            ++nGuns;
            addName(guns, hudinfo::EquipName(w.archId));
        }
    }
    if (!anyGroups && nGuns)
    {
        m.groups[0] = guns.empty() ? std::to_wstring(nGuns) + (nGuns == 1 ? L" GUN" : L" GUNS") : joined(guns);
        m.groupNum[0] = 1;
        m.nGroups = 1;
    }
    m.activeGroup = anyGroups ? -1 : 0; // the row of the active group (none of the rows: none lit)
    for (int i = 0; anyGroups && i < m.nGroups; ++i)
        if (m.groupNum[i] == activeNum)
            m.activeGroup = i;
    m.locked = m.target && m.tBars && hudinfo::MissileLock() >= 1.0f; // a lock is on a ship (the reader reads 1 on a station too)

    // ---- missiles homing on the player
    m.missiles = 0;
    if (g_haveKin)
        for (const space::Missile& mi : space::Missiles())
            if (mi.targetsPlayer && m.missiles < 3)
                m.missileAng[m.missiles++] = Bearing(mi.pos, g_kin);

    {
        float cur = 0, mx = 0;
        bool up = true;
        // (the game also switches a whole shield off for some seconds while something is inside it - cargo thrown out, a mine laid:
        // Common.dll CEShield's IntruderChecker. Only one that went off at or under its offline threshold has failed)
        static bool stood = false, failed = true;
        static u32 ship = 0, generator = 0; // (whose they are: another ship or another shield starts anew)
        if (const u32 g = g_haveSelf ? g_self.shieldArch : generator; std::exchange(ship, me) != me || std::exchange(generator, g) != g)
            stood = false, failed = true, generator = g;
        if (!space::ShieldOf(me, cur, mx, up) || up)
            failed = !(stood = true);
        else if (std::exchange(stood, false))
        {
            const float at = g_haveSelf ? space::ShieldOfflineThreshold(g_self.shieldArch) : -1.0f;
            failed = !(mx > 0 && cur / mx > (at >= 0 ? at + 0.05f : 0.5f)); // (a little over: it climbs from the moment it fails)
        }
        m.shieldUp = up || !failed;
    }

    // ---- the game's own warnings, read from the alerts themselves (hudvis): the value the game uses, at the moment it uses it
    {
        // (the zone's is a byte of the game's, which a load leaves as the last flight had it until the game next looks at the ship's zone: standing from
        // the flight's first frame on, it is believed once the alerts are armed; another system's likewise)
        static double flight = -1, since = 0;
        static u32 system = 0;
        static bool seenOff = false;
        const bool on = hudvis::AlertSeen(hudvis::kRadiation);
        const u32 sys = fl::PlayerSystem();
        if (const bool other = OtherFlight(flight); std::exchange(system, sys) != sys || other)
            seenOff = false, since = flclock::WallSec();
        seenOff = seenOff || !on;
        m.radiation = on && (seenOff || flclock::WallSec() - since >= kArmS);
    }
    m.lag = hudvis::AlertSeen(hudvis::kLag);
    m.tail = hudvis::AlertSeen(hudvis::kTail);
    // the game names no ship for the tail: the nearest ship astern within its 500 m, else straight behind, the bottom of the ring
    g_tailShip = 0;
    if (m.tail)
    {
        m.tailAng = 90;
        float best = 600;
        if (g_haveKin)
            for (const space::Contact& c : all)
            {
                const float back = (c.pos[0] - g_kin.pos[0]) * g_kin.rot[2] + (c.pos[1] - g_kin.pos[1]) * g_kin.rot[5] + (c.pos[2] - g_kin.pos[2]) * g_kin.rot[8];
                if (c.ship && c.id != me && c.distance < best && back > 0)
                    best = c.distance, m.tailAng = Bearing(c.pos, g_kin), g_tailShip = c.id;
            }
    }

    // ---- the objective
    ObjectiveStep st = {};
    const u32 oseq = HostObjectiveNow(&st);
    // the text read at every pass, not only on a new sequence (a load restores the objective with the same sequence the
    // last session ended on: the headline stayed empty after loading a mission save)
    {
        static u32 textWas = 0xFFFFFFFF;
        if (oseq != g_objSeq || st.textId != textWas)
        {
            g_objSeq = oseq, textWas = st.textId;
            m.objective = hudinfo::ObjectiveLine(st.textId);
            g_objRefs.assign(st.refs, st.refs + std::clamp(st.refCount, 0, 4));
        }
    }
    // the protected ship's hull beside the headline: the friendly ship the objective names (its refs), else the friendly
    // ships the mission marks (a convoy: the weakest one's hull; of ones as weak the last one kept, so its name does not change by
    // turns)
    const u32 protectWas = g_protectShip;
    m.protect = -1, g_protectShip = 0;
    m.tMission = false;
    for (u32 ref : g_objRefs)
    {
        const u32 obj = space::ObjectiveObject(ref, all);
        if (obj && m.target && obj == m.targetId) // the objective names the target (Focus's lane rule)
            m.tMission = true;
        for (const space::Contact& c : all)
            if (obj && c.id == obj && friendly(c))
                m.protect = std::max(0.0f, c.health), g_protectShip = c.id;
    }
    if (m.protect < 0 && !m.objective.empty())
    {
        u32 marks[32]; // the mission's objects as the autopilot's objective run reads them (marks + objective refs)
        const int nMarks = views::ApMissionObjects(marks, 32, all);
        for (const space::Contact& c : all)
            if (friendly(c) && c.id != me && std::find(marks, marks + std::max(0, nMarks), c.id) != marks + std::max(0, nMarks) &&
                (m.protect < 0 || std::max(0.0f, c.health) < m.protect || (c.id == protectWas && std::max(0.0f, c.health) == m.protect)))
                m.protect = std::max(0.0f, c.health), g_protectShip = c.id;
    }

    // ---- the maneuver
    space::Pilot p;
    const bool havePilot = space::ReadPilot(p);
    int kind = 0; // 1 goto 2 dock 3 formation 4 lane 5 jump 6 cruise charge
    hudinfo::LaneRun lane;
    hudinfo::Jump jump;
    // A jump is a dock with the gate (docs\game\hud.md "HUD 2 readers"): its sequence, tunnel and jump-in are
    // hudinfo::Jumping; the approach to the gate (requested / queued / granted) shows as JUMP toward the gate's system
    // too, and the far gate's dock tail after the jump-in (Docking() false) shows nothing - never "DOCK" at an arrival.
    hudinfo::Dock dock;
    const bool docking = hudinfo::Docking(dock);
    const bool jumping = hudinfo::Jumping(jump) || (havePilot && p.jumping);
    bool gateDock = false;
    if (jumping)
        kind = 5;
    else if (havePilot && p.lane)
        kind = 4;
    else if (havePilot && p.op == 7 && docking)
    {
        jump.toward = hudinfo::JumpToward(tid);
        gateDock = !jump.toward.empty();
        kind = gateDock ? 5 : 2;
    }
    else if (havePilot && p.op == 2)
        kind = 1;
    else if (havePilot && p.op == 10)
        kind = 3;
    else if (m.cruise == 1)
        kind = 6;
    {
        static JumpTold told;
        static double flight = -1;
        if (OtherFlight(flight))
            told = JumpTold();
        const bool reads = kind == 5;
        if (reads || kind == 0) // (another maneuver: that one is told)
        {
            const bool on = told.Step(reads, jump.toward, fl::PlayerSystem(), Letterboxed(), flclock::WallSec());
            if (on && !reads)
                jump.toward = told.toward, jump.secondsLeft = 0;
            kind = on ? 5 : 0;
        }
        else
            told = JumpTold();
    }
    m.man = kind != 0;
    // the keyboard form's maneuver row: free flight when none runs (cruise charging included); on a lane / jump what the
    // game's own bar lights, the pilot op's button (the dock maneuver's through a ride and a jump: ManeuverSlot,
    // docs\game\flight.md "Jumps"), never free flight there: a phase whose op is free flight or unread lights DOCK, the
    // maneuver a ride and a jump are (-1 draws FREE FLIGHT lit, the Model's default before any read)
    const int opSlot = havePilot ? ManeuverSlot(p.op) : -1;
    m.manRun = kind == 0 || kind == 6 ? 0 : kind <= 3 ? kind : opSlot > 0 ? opSlot : 2;
    m.progress = -1;
    m.eta.clear();
    m.manDest.clear();
    u32 obj = 0;
    switch (kind)
    {
    case 1: m.manName = L"GOTO", m.manIcon = flicons::Goto, m.manCol = kActive, obj = tid; break;
    case 2: m.manName = L"DOCK", m.manIcon = flicons::Dock, m.manCol = kActive, obj = tid; break;
    case 3: m.manName = L"FORMATION", m.manIcon = flicons::Formation, m.manCol = kActive, obj = p.leader; break;
    case 4: m.manName = L"TRADE LANE", m.manIcon = flicons::Lane, m.manCol = kActive, obj = p.laneExit; break;
    case 5: m.manName = L"JUMP", m.manIcon = flicons::JumpGate, m.manCol = kCyan, obj = gateDock ? tid : 0; break;
    case 6: m.manName = L"CRUISE CHARGING", m.manIcon = flicons::Cruise, m.manCol = kCyan; break;
    default: m.manName.clear(); break; // (was kept: `hud2 state` showed "TRADE LANE" long after the ride)
    }
    if (kind == 1 || kind == 2)
        m.manDest = Upper(m.tName);
    // a dock with a trade lane ring is the way onto the lane: LANE and the lane's far end (the known bug "DOCK TRADE
    // LANE RING"); the far end is what the game's own lane name puts after its arrow
    if (kind == 2 && tid && (tType & space::kTradelaneRing))
    {
        m.manName = L"LANE", m.manIcon = flicons::Lane;
        const std::wstring ln = hudinfo::LaneName(tid);
        const size_t arrow = ln.find(L"->");
        if (arrow != std::wstring::npos)
            m.manDest = Upper(ln.substr(arrow + 2));
    }
    else if (kind == 3 && p.leader)
        m.manDest = Upper(space::SpeakerName(p.leader));
    // the ship's position as the server keeps it (on a lane the client's kinematics stand still: 2 m/s read on a
    // ride) and the speed from its change at this 10 Hz rate
    float me3[3] = {};
    const bool haveMe = space::ObjectPos(me, me3) || (g_haveKin && (memcpy(me3, g_kin.pos, sizeof(me3)), true));
    {
        static float last[3] = {};
        static double lastT = 0;
        const double now = flclock::WorldSec(); // (world time: below 10 fps the world steps less than the frame, gameclock.h)
        if (haveMe && lastT > 0 && now - lastT > 0.02)
        {
            const float dx = me3[0] - last[0], dy = me3[1] - last[1], dz = me3[2] - last[2];
            g_posSpeed = sqrtf(dx * dx + dy * dy + dz * dz) / static_cast<float>(now - lastT);
        }
        if (haveMe)
        {
            for (int i = 0; i < 3; ++i)
                g_move[i] = me3[i] - last[i];
            memcpy(last, me3, sizeof(last)), lastT = now;
        }
    }
    // A lane ride (until the readers have the lane run, hudinfo::Lane): the whole lane from the game's own links (the
    // system file's next_ring / prev_ring) walked both ways from the ride's entry ring to both ends; the ride ends at
    // the end the ship moves toward (its server position's change: on a lane the entry stays, the exit field names a
    // leg and was seen equal to the entry at the ride's start). Cached per entry ring.
    const bool laneRead = kind == 4 && hudinfo::Lane(lane);
    if (kind == 4 && !laneRead && p.laneEntry && haveMe)
    {
        if (g_laneKey[0] != p.laneEntry)
        {
            g_laneKey[0] = p.laneEntry, g_laneFinal = 0;
            for (int dir = 0; dir < 2; ++dir)
            {
                g_laneEnds[dir].assign(1, p.laneEntry);
                u32 r = p.laneEntry;
                for (int guard = 0; guard < 64; ++guard)
                {
                    u32 next = 0, prev = 0;
                    if (!space::LaneLinks(r, next, prev))
                        break;
                    const u32 step = dir ? next : prev;
                    if (!step)
                        break;
                    r = step;
                    g_laneEnds[dir].push_back(r);
                }
            }
        }
        // which way: the end the last 10 Hz step moved toward
        int best = -1;
        float bestDot = 0;
        for (int dir = 0; dir < 2; ++dir)
        {
            float ep[3];
            if (g_laneEnds[dir].size() < 2 || !space::ObjectPos(g_laneEnds[dir].back(), ep))
                continue;
            const float dot = (ep[0] - me3[0]) * g_move[0] + (ep[1] - me3[1]) * g_move[1] + (ep[2] - me3[2]) * g_move[2];
            if (dot > bestDot)
                bestDot = dot, best = dir;
        }
        if (best >= 0)
        {
            g_laneFinal = g_laneEnds[best].back();
            g_laneRings = g_laneEnds[best];
        }
        if (g_laneFinal)
            obj = g_laneFinal;
    }
    u32 laneFinal = g_laneFinal;
    std::vector<u32>& laneRings = g_laneRings;
    float etaRaw = -1;   // the model's time left this refresh (goto / dock / gate approach / lane ride), g_eta's input
    uint64_t etaKey = 0; // what it counts to
    if (obj && haveMe)
    {
        float pos[3];
        if (space::ObjectPos(obj, pos))
        {
            const float dx = pos[0] - me3[0], dy = pos[1] - me3[1], dz = pos[2] - me3[2];
            const float d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (kind != g_manKind || obj != g_manObj || d > g_manD0)
                g_manKind = kind, g_manObj = obj, g_manD0 = std::max(d, 1.0f);
            m.progress = Clampf(1 - d / g_manD0, 0, 1);
            // the time left: a goto, a dock (a base, a lane ring, the approach to a gate) from the ship's flight model
            // (GitHub 96: distance / momentary speed was off by -11..+12 s on a dock, +100..800 s at a lane's entry); a
            // formation's leader moves: distance / speed as before; a lane ride by the lane law below (none on its
            // first frames, before its direction is known)
            if (kind == 1 || kind == 2 || kind == 5)
                etaRaw = hudinfo::ArrivalEta(obj, kind != 1), etaKey = EtaKey(kind, obj);
            else if (kind == 3)
                m.eta = Clock(m.speed > 5 ? d / m.speed : -1);
            // the rings still ahead: nearer the end than the ship, the last ring among them (its distance 0), the entry
            // ring not (the ride leaves it; at the start the ship rests beside it and read as behind it). GitHub 96: the
            // last ring was counted twice and the entry ring in the first frames, then hudinfo's read after the second
            // ring stepped 10 -> 8 on a lane of ten rings.
            if (kind == 4 && !laneRead && obj == laneFinal)
            {
                int n = 0;
                for (u32 r : laneRings)
                {
                    float rp[3];
                    if (r != p.laneEntry && space::ObjectPos(r, rp) &&
                        sqrtf((pos[0] - rp[0]) * (pos[0] - rp[0]) + (pos[1] - rp[1]) * (pos[1] - rp[1]) +
                              (pos[2] - rp[2]) * (pos[2] - rp[2])) < d)
                        ++n;
                }
                lane.ringsLeft = n;
            }
        }
    }
    else
        g_manKind = kind, g_manObj = 0;
    if (laneRead)
        etaRaw = lane.eta, etaKey = EtaKey(4, p.laneEntry);
    // queued at the dock: the wait (its holder's release: hudinfo::QueueWait) and our own leg as one countdown when the
    // wait is known, else the owner's words in place of it (the countdown starts afresh after the wait)
    const bool dockQueued = docking && (kind != 5 || gateDock) && eta::QueuedWords(kind, dock.state) != nullptr;
    const float wait = dockQueued && etaKey && obj ? hudinfo::QueueWait(obj) : -1.0f;
    // before the answer: the queue foretold from the lists (our request imminent, every terminal we fit held) - the
    // words, not our own leg's countdown, which the queue would hold back (hudinfo::QueuePredicted)
    const bool foretold = docking && (kind == 2 || (kind == 5 && gateDock)) && dock.state == 1 && etaKey && obj &&
                          hudinfo::QueuePredicted(obj);
    const wchar_t* queued = dockQueued ? eta::QueuedWords(kind, dock.state, eta::QueuedLeft(etaRaw, wait) >= 0)
                            : foretold ? eta::QueuedWords(kind, 2)
                                       : nullptr;
    if (queued)
        etaRaw = -1;
    else if (dockQueued)
        etaRaw = eta::QueuedLeft(etaRaw, wait);
    // the wait known from now: a new plan, counted afresh at once (the countdown otherwise follows a model above it only
    // after a second: dock_queue run q2, 29 Nov 2026, 5.5 s short through that second); through the grant the same plan
    static bool queueKnown = false;
    const bool known = dockQueued && !queued;
    if (known && !queueKnown)
        g_eta.plan = 0;
    queueKnown = known;
    // every refresh: none resets it; on the world clock, the models' (a distance over a world speed, the lane law)
    const float etaShown = g_eta.Update(etaKey, etaRaw, flclock::WorldSec());
    if (etaKey) // the countdown's recorder (hudinfo etarec; off: nothing)
        hudinfo::ArrivalShown(static_cast<int>(etaKey >> 32), etaRaw, etaShown,
                              exe::LetterboxAmount.ok() && Mem<float>(exe::LetterboxAmount) > 0.0f);
    if (etaKey && kind != 4)
        m.eta = queued ? std::wstring(queued) : Clock(etaShown);
    if (kind == 5 && gateDock) // the approach to the gate: the distance's progress (an ordinary dock's), no countdown yet
        jump.secondsLeft = -1;
    if (kind == 4 && lane.ringsLeft >= 0 && !laneRead)
    {
        wchar_t b[64];
        swprintf_s(b, lane.ringsLeft == 1 ? L"%d RING" : L"%d RINGS", lane.ringsLeft);
        m.eta = b + (m.eta.empty() ? std::wstring() : kDot + m.eta);
    }
    if (laneRead)
    {
        // the bar fills over the whole ride (the reader's progress along the lane from the entry ring); the distance to
        // the exit ring restarted at every ring and read as an empty bar
        m.progress = lane.progress >= 0 ? lane.progress : -1;
        wchar_t b[64];
        if (lane.ringsLeft >= 0)
        {
            swprintf_s(b, lane.ringsLeft == 1 ? L"%d RING" : L"%d RINGS", lane.ringsLeft);
            m.eta = b;
            if (const std::wstring left = Clock(etaShown); !left.empty())
                m.eta += kDot + left;
        }
        if (!lane.toward.empty())
            m.manDest = Upper(lane.toward);
    }
    if (kind == 5)
    {
        m.manDest = Upper(jump.toward);
        if (jump.secondsLeft >= 0)
            m.eta = Clock(jump.secondsLeft);
    }
    g_etaSec = kind == 5 && jump.secondsLeft >= 0 ? jump.secondsLeft : etaKey ? etaShown : -1;
    g_etaRaw = etaKey ? etaRaw : -1;
    if (kind == 6)
        m.manDest.clear();
    // the autopilot
    m.ap = g_ctx.autopilot;
    m.apMode.clear();
    m.wait.clear();
    if (m.ap)
    {
        const apmode::Mode am = views::ApMode();
        if (am != apmode::Mode::Off)
        {
            m.apMode = apmode::Verb(am);
            if (views::ApTarget())
            {
                const std::wstring n = Upper(hudinfo::DisplayName(views::ApTarget()));
                if (!n.empty())
                    m.apMode += L" " + n;
            }
        }
        else if (views::ApObjectiveOn())
            m.apMode = L"MISSION";
        if (const wchar_t* why = WaitReason())
            m.wait = why;
    }
    m.turret = g_ctx.turret;

    // ---- contextual information (hud_info)
    m.info.clear(), m.infoTractor = 0;
    m.event.clear();
    m.timer.clear();
    if (o.hudInfo)
    {
        const hudinfo::Dock& dk = dock;
        if (docking && dk.state > 0)
        {
            static const wchar_t* kDock[] = {L"", L"DOCK REQUESTED", L"DOCK QUEUE", L"DOCKING GRANTED", L"DOCKING"};
            static const wchar_t* kGate[] = {L"", L"JUMP REQUESTED", L"JUMP QUEUE", L"JUMP GRANTED", L"JUMPING"};
            static const wchar_t* kLane[] = {L"", L"LANE REQUESTED", L"LANE QUEUE", L"LANE GRANTED", L"ENTERING LANE"};
            const bool laneDock = !gateDock && (tType & space::kTradelaneRing);
            // (queued: the chip's time reads QUEUED, eta::QueuedWords; here only the place in the queue)
            m.event = dk.state == 2 ? std::wstring() : (gateDock ? kGate : laneDock ? kLane : kDock)[std::clamp(dk.state, 0, 4)];
            if (dk.state == 2 && dk.queue >= 0)
                m.event = L"QUEUE " + std::to_wstring(dk.queue);
            if (dk.bay >= 0)
                m.event += (m.event.empty() ? std::wstring() : std::wstring(kDot)) + L"BAY " + std::to_wstring(dk.bay);
        }
        const float timer = hudinfo::MissionTimer();
        if (!Clock(timer).empty())
        {
            m.timer = std::wstring(L"TIME ") + Clock(timer); // (first in info: the lean nav takes it out there)
            m.info += (m.info.empty() ? L"" : kDot) + m.timer;
        }
        if (hudinfo::TractorActive())
            m.info += (m.info.empty() ? L"" : kDot) + std::wstring(kTractorActive), m.infoTractor = static_cast<int>(m.info.size());
        if (kind != 3 && form.leader && form.leader != me)
            m.info += (m.info.empty() ? L"" : kDot) + std::wstring(L"FORMATION ") + Upper(space::SpeakerName(form.leader));
    }
    Place(m, kind == 5);

    // ---- the state
    m.state = g_ctx.turret        ? State::Turret
              : views::ApSteers() ? State::Autopilot
              : g_combat          ? State::Combat
              : m.cruise == 1     ? State::CruiseCharge
              : (kind && kind != 6) ? State::Maneuver
                                  : State::Calm;

    // ---- the context line (at most three; never one a panel shows; contextual). Not while the pad drives one of
    // FLUF's windows (flufaware::OwnsPad): its buttons mean CLICK / CLOSE there, the prompt bar says so (A3:
    // "B REVERSE" showed under FLUF's nav map while B closed it)
    m.nCtx = 0, m.nLanes = 0;
    contextact::Does does = contextact::Does::Nothing;
    using A = presets::Action;
    // The cruise prompt lives in this line, in the left lane (CtxSide: the ship's movement) - the teaching lane at the
    // screen's bottom edge (hud2_presets.md 1.5: the context line holds the teaching glyphs, "CRUISE in calm" among
    // them) - in every preset: Focus's left its band (B13: "the cruise prompt itself can live at
    // the edge of the screen rather than at the center. It's crowded."), Standard's left its reticle lane above the
    // ship's nose the same day ("Yes, move it"; hud2_flight.md 6.2): [Y] CRUISE in calm after an actionable target's DOCK /
    // TRACTOR, [Y] CANCEL CRUISE first while it charges; Focus's band / Standard's ring interior keep the state without a
    // glyph (Standard: the charge seconds, then CRUISE ON in the same slot under the speed - nothing under the ring, hud2_flight.md 1.5).
    if (o.hudContext == 0 && !flufaware::OwnsPad())
    {
        switch (m.state)
        {
        case State::Turret: AddCtx(A::Turret, L"EXIT TURRET"); break;
        case State::Autopilot:
            AddCtx(A::Autopilot, L"TAKE CONTROL"); // a verb (the round 4 critique: "AUTOPILOT OFF" read as a state)
            AddCtx(A::GoalPanel, L"GOALS");
            break;
        case State::Combat:
            AddCtx(A::Reverse, L"REVERSE");
            AddCtx(A::Turret, L"TURRET VIEW"); // (the legend's title for it, padhud.cpp; leaving it says EXIT TURRET)
            break;
        case State::CruiseCharge: // (the cancel first: one prompt, one place - the ring / band show only the state word)
            AddCtx(A::Cruise, L"CANCEL CRUISE");
            if (tDock)
                AddCtx(A::Context, L"DOCK", true);
            break;
        case State::Maneuver:
            if (kind == 4 || kind == 5)
                AddCtx(A::Hub, h2::ButtonWord(h2::kBnMap));
            else
                AddCtx(A::FreeFlight, kind == 2 ? (m.manName == L"LANE" ? L"ABORT LANE" : L"ABORT DOCK") : kind == 3 ? L"LEAVE FORMATION" : L"STOP");
            break;
        case State::Calm:
            if (m.cruise == 2)
                AddCtx(A::FreeFlight, L"CANCEL CRUISE"); // (one word for leaving cruise, charging or on: OW 2440)
            does = contextact::Of({m.target, tDock, m.tLootReach}, [] { return maneuverbar::Takes(ai::OpGoto); });
            if (does == contextact::Does::Dock)
                AddCtx(A::Context, L"DOCK", true);
            TractorCtx(true); // (loot in reach: before the teaching prompts, as its ring spot had precedence)
            if (m.cruise == 0) // (the cruise prompt, above)
                AddCtx(A::Cruise, L"CRUISE");
            if (does == contextact::Does::Goto)
                AddCtx(A::Context, h2::ButtonWord(h2::kBnGoto)); // (GOTO: the game's own word, ids 3051)
            else if (!m.target) // (the keyboard has no SmartTarget: its nearest-enemy key is the game's own)
            {
                const A a = m.kbm && m.enemies > 0 ? A::TargetNearest : A::TargetSmart;
                AddCtx(a, presets::TargetPressWord(a, false, m.enemies > 0));
            }
            if (m.kbm) // (the pad's LB TARGETS / WHEEL sit under the reticle ring in calm flight)
                AddCtx(A::TargetPicker, L"TARGETS");
            break;
        }
        // the tractor's prompts in every other state (calm placed them above), after the state's own prompts - they left
        // their spot under the reticle ring on 31 Oct 2026; A's one-item form only where A is the context's (a
        // fight: B / X are REVERSE / TURRET)
        if (m.state != State::Calm)
            TractorCtx(m.state == State::Combat);
    }

    // ---- alerts (edges) and the slots they light
    AlertPromptsNow(m);
    const float shield = m.shield < 0 ? 0 : m.shield;
    // armed 1.5 s after entering space, and only on a live hull: a load read the hull / shield as 0 for a moment and
    // fired HULL CRITICAL - NO NANOBOTS on a whole ship (FIX2 release captures); unarmed, the edges just follow the values
    if (flclock::WallSec() - g_spaceSince < kArmS || m.hull <= 0)
    {
        if (g_haveSelf && g_self.shieldMax > 0)
            g_prevShield = shield;
        g_prevHull = m.hull >= 0 ? m.hull : 1;
        g_prevMissiles = m.missiles;
        g_prevFree = g_haveSelf ? g_self.holdFree : 1;
    }
    if (g_haveSelf && g_self.shieldMax > 0 && shield <= 0.25f && g_prevShield > 0.25f)
    {
        Alert(L"SHIELD FAILING", kHostile, -1, h2::kAlertShield);
        m.alertSlots |= 2;
        if (m.batt > 0)
            AlertPrompt(A::Battery, L"BATTERY");
        AlertNone(L"NO BATTERIES \x00B7 BREAK OFF");
    }
    if (m.hull >= 0 && m.hull <= 0.25f && g_prevHull > 0.25f)
    {
        Alert(L"HULL CRITICAL", kHostile, 1, h2::kAlertHull);
        m.alertSlots |= 1;
        if (m.nano > 0)
            AlertPrompt(A::Nanobot, L"NANOBOTS");
        AlertNone(L"NO NANOBOTS \x00B7 BREAK OFF");
    }
    if (m.missiles > g_prevMissiles)
    {
        Alert(L"MISSILE INCOMING", kHostile, 1, h2::kAlertMissile);
        m.alertSlots |= 4;
        if (m.cm > 0)
            AlertPrompt(A::Cm, L"COUNTERMEASURE");
        AlertNone(L"NO COUNTERMEASURES \x00B7 EVADE");
    }
    if (hudinfo::CruiseDisrupted(0.2f))
    {
        Alert(L"CRUISE DISRUPTED", kAmber, 0, h2::kAlertDisrupted);
        AlertPrompt(A::Cruise, L"RECHARGE");
    }
    // entering a damaging zone: a card once, the nav's line after it
    {
        static bool radiationWas = false;
        if (m.radiation && !radiationWas && flclock::WallSec() - g_spaceSince >= kArmS)
        {
            Alert(L"RADIATION", kAmber, 1, h2::kAlertRadiation);
            AlertNone(L"LEAVE THE ZONE");
        }
        radiationWas = m.radiation;
    }
    const float free = g_haveSelf ? g_self.holdFree : 1;
    if (g_haveSelf && free >= 0 && free < 1 && g_prevFree >= 1)
    {
        Alert(L"CARGO HOLD FULL", kChrome, 0, h2::kAlertHoldFull);
        AlertNone(L"NO ROOM FOR LOOT");
    }
    TractorCard();
    if (g_haveSelf && g_self.shieldMax > 0)
        g_prevShield = shield;
    g_prevHull = m.hull >= 0 ? m.hull : 1;
    g_prevMissiles = m.missiles;
    g_prevFree = free;
    // a slot lights in its meaning's colour while its alert's condition holds and while the card naming it shows (the
    // round 4 critique: the empty countermeasure slot stayed dark under NO COUNTERMEASURES); an empty or missing answer
    // lights amber (#E8A33A, border and icon); a used-up slot (count 0) stays lit amber while it is empty
    LightSlots(m, g_haveSelf && g_self.shieldMax > 0 && shield <= 0.25f);
}

// ---------------------------------------------------------------- the debug states (the mock-up's, over the live HUD)
// The fill itself is hud2_simfill.h's (game-free: the design bench runs it too); these are the game's hooks for it.
struct GameSimHooks
{
    void AddCtx(presets::Action a, const wchar_t* label, bool dock = false) { hud2::AddCtx(a, label, dock); }
    void AlertPrompt(presets::Action a, const wchar_t* label) { hud2::AlertPrompt(a, label); }
    void TorpedoPrompt(Model& m, presets::Action a) { hud2::TorpedoPrompt(m, a); }
    void TractorCtx(bool aFree) { hud2::TractorCtx(aFree); }
    bool& combat = g_combat;
    float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    int lootN = g_simLootN;
    std::wstring lootName = g_simLootName, lootDist = g_simLootDist;
};
void Simulate(Model& m)
{
    if (g_sim.empty())
        return;
    GameSimHooks h;
    SimFill(m, g_sim, h);
    // debug `hud2 simmark` (issue 77's crossing): the sim target's place, still or to and fro
    if (g_simMark.on && m.target)
    {
        float t = 0;
        if (g_simMark.sec > 0)
        {
            const float ph = fmodf(static_cast<float>(flclock::WallSec() - g_simMark.t0) / g_simMark.sec, 2.0f);
            t = ph <= 1 ? ph : 2 - ph;
        }
        if (!m.targetId)
            m.targetId = 424242;
        m.tMark.onScreen = true, m.tMark.r = 0.02f * h.H;
        m.tMark.x = (g_simMark.x0 + (g_simMark.x1 - g_simMark.x0) * t) * h.W;
        m.tMark.y = (g_simMark.y0 + (g_simMark.y1 - g_simMark.y0) * t) * h.H;
    }
}
void ReticleIn(reticlerules::HudIn& in)
{
    ReticleOf(g_m, in); // (the model's half: hud2_simfill.h, shared with the design bench's situations)
    in.ship =g_haveSelf ? g_self.shipArch : 0, in.shieldArch = g_haveSelf ? g_self.shieldArch : 0;
    in.hullMax = g_haveSelf ? g_self.hullMax : 0, in.shieldMax = g_haveSelf ? g_self.shieldMax : 0;
    in.batteries = g_haveSelf ? g_self.batteries : -1, in.nanobots = g_haveSelf ? g_self.nanobots : -1; // (Self's 0 is a count)
    in.reportSeq = g_report.seq, in.reportAt = g_report.at, in.reportSide = g_report.side, in.reportBearing = g_report.bearing;
}
void ThreatIn(threatrules::In& in)
{
    in.poseOk = g_haveKin;
    if (g_haveKin)
    {
        std::copy(g_kin.pos, g_kin.pos + 3, in.shipPos), std::copy(g_kin.rot, g_kin.rot + 9, in.shipRot);
        std::copy(g_kin.vel, g_kin.vel + 3, in.shipVel);
    }
    in.shipArch = g_haveSelf ? g_self.shipArch : 0;
}
Bars BarsOf(const space::Contact& c)
{
    Bars b;
    b.shown = c.ship || (c.health >= 0 && c.health < 0.999f && !(c.type & space::kPlanet));
    b.hull = c.health;
    float cur = 0, mx = 0;
    bool up = false;
    if (space::ShieldOf(c.id, cur, mx, up))
        b.fitted = mx > 0, b.shield = mx > 0 ? (up ? cur / mx : 0) : -1;
    return b;
}
int ThingOf(const space::Contact& c)
{
    return c.ship                                                                   ? h2::kThingShip
           : (c.type & space::kLoot)                                                ? h2::kThingLoot
           : (c.type & space::kCelestial)                                           ? h2::kThingPlanet
           : (c.type & (space::kJumpGate | space::kJumpHole | space::kAirlockGate)) ? h2::kThingGate
           : (c.type & space::kTradelaneRing)                                       ? h2::kThingLane
                                                                                    : h2::kThingStation;
}
flicons::Icon IconOfThing(const space::Contact& c)
{
    switch (ThingOf(c))
    {
    case h2::kThingLoot: return flicons::Loot;
    case h2::kThingPlanet: return flicons::Planet;
    case h2::kThingGate: return flicons::JumpGate;
    case h2::kThingLane: return flicons::Lane;
    default: return (c.type & (space::kStation | space::kDockingRing)) ? flicons::Station : flicons::Waypoint;
    }
}
int g_simLootN = 0;
std::wstring g_simLootName, g_simLootDist;
SimMark g_simMark;
} // namespace hud2
