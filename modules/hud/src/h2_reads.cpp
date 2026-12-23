// The new flight HUD's reads of the game and the fill of its model (h2_reads.h). ASCII only, as hud2.cpp.
#include "h2_reads.h"

#include "flexe.h"
#include "game/gamekeys.h"
#include "game/aimlead.h"
#include "game/ai.h"
#include "game/baseinfo.h"
#include "game/cargoscan.h" // (what the player's last scan found)
#include "game/commwin.h" // (who speaks)
#include "game/contactlist.h"
#include "game/dealers.h"
#include "game/equiplost.h" // (the Neural Net's lines counted)
#include "game/gamedata.h"
#include "game/fl.h"
#include "game/gamemode.h"
#include "game/hostcalls.h"
#include "game/hudinfo.h"
#include "game/indicators.h"
#include "game/mpgroup.h" // (what another player asks for)
#include "h2_playerink.h"
#include "game/nntabs.h"
#include "game/nnwin.h" // (the Neural Net's windows' buttons)
#include "game/patrolscan.h"
#include "game/prof.h"
#include "game/room.h"
#include "game/screens/modwindows.h"
#include "game/screens/threat_rules.h" // (how far the threat facts list a ship: ListRange)
#include "game/space.h"
#include "game/subtarget.h" // (the game's part keys under HUD 2)
#include "text.h"
#include "h2_ask.h" // (the cargo demand stands)
#include "h2_menus.h" // (a window over the flight: its panels)
#include "h2_dock.h"
#include "h2_edgesfill.h" // the top left and the edges' facts (plan_050 unit 10)
#include "h2_game.h"
#include "h2_gamefin.h"
#include "h2_head.h"
#include "h2_lbfill.h"  // the pad's LB layer's facts (plan_050 unit 11)
#include "h2_manfill.h" // the maneuver row: the game's bar's buttons
#include "h2_navread.h" // the navigation line toward the first waypoint
#include "h2_pics.h"
#include "h2_subsfill.h"    // the subtitles the Subtitles module laid out (core\ui\subsbox.h)
#include "h2_talkfill.h"    // who is talking: the side chat and the spoken line (core\ui\talk.h)
#include "h2_threatsfill.h" // the threats' bodies and the shots at the ship
#include "h2/h2_allies.h" // who fights on the player's side
#include "h2/h2_buttonnames.h"
#include "h2/h2_wake.h" // what wakes the contact list in calm
#include "h2/h2_sphere.h"   // the threat sphere: how the camera sees the ship (EyeRoll)
#include "h2/h2_text.h"
#include "h2/h2_wire.h" // the target's wire view: how the player's ship stands to it (WireRoll)
#include "hud2_click.h" // (the pointer's slot over the row: HostHotHovered)
#include "hud2_data.h"
#include "hud2_frame.h"
#include "safemem.h"
#include "skinover.h" // HelpNow
#include "str.h"
#include "text.h"
#include "ui/flufaware.h" // (FLUF's windows over the flight HUD)
#include "ui/talk.h"
#include "ui/ui.h"
#include "ui/uiopt.h"
#include "ui/views.h"
#include "ui/winplates.h" // (guarded reads and writes of a control)

#include <algorithm>
#include <utility>

namespace hud2
{
// ---- hud2.cpp's, read here alone (with hud2_data.h's: all the new flight HUD still takes from the old one's step)
extern reticlemodel::Model& g_reticle;
extern threatmodel::Model& g_threat;
extern std::vector<surfacerange::Range> g_ranges; // this frame's surface ranges, by id
extern FrameState g_fs;                           // (how far the flight HUD is in: FrameState::t)
extern u32 g_slowRuns;                            // how many 10 Hz refreshes there were
extern unsigned& g_wakeShown;                     // the parts awake (hudwake: the one wake rule, hud_fade)
bool TalkOn();
bool Letterboxed();
bool HudHidden();
bool RowsOnly();

// ---- the frame's model and what its rules carry from frame to frame
h2::Model g_coreModel;
static h2::Arrivals g_coreArrivals;               // (the contacts' arrival numbers)
static std::vector<h2gamefill::Name> g_coreNames; // (the listed ships' names, kept while they are listed: DisplayName once each)
static h2gamefin::Carry g_coreFin;                // (unit 12's: the lost items and the objective's arrival, h2_gamefin.h)
static u32 g_frames = 1, g_filledAt = 0;          // HUD 2's frames, and the one the model was last filled in (0: none; ModelText)
static gamemode::Mode g_mode = {};                // the game's mode as that fill found it
// TEST ONLY (`hud2 core clockpin on|off`, the hudlook lane's same-moment pictures): HUD 2's own clock (the given's t and the draw
// kit's) held at one reading, so a held world frozen in game time (`fixeddt 1000`) can be drawn in several looks at one moment
// `hud2 core clockpin step <s>`: held, and moved on by s at each of HUD 2's frames (a clip read back slower than it plays: 60/s
// frames each 1/60 s apart on HUD 2's clock however long the read-back takes)
static bool g_clockPin = false;
static double g_clockPinT = 0;
static double g_clockStep = 0;
static long long g_clockSteps = 0; // (the steps taken: `hud2 core clockpin` alone prints them)
static double PinnedSec() { return g_clockPinT; }
static double PinnedSpeechSec() { return gameclock::SpeechSec(g_clockPinT); }
double HudSec() { return g_clockPin ? g_clockPinT : flclock::WallSec(); }
std::string ClockPin(std::istream& in)
{
    std::string a;
    in >> a;
    double step = 0;
    if (a == "step" && !(in >> step && step > 0 && step < 1))
        return "usage: hud2 core clockpin step <seconds a frame, 0..1>";
    if (a != "on" && a != "off" && a != "step")
        return std::string("usage: hud2 core clockpin on|off|step <s> (now ") + (g_clockPin ? "on" : "off") + ", t " +
               std::to_string(HudSec()) + ", steps " + std::to_string(g_clockSteps) + ")";
    if (!g_clockPin) // (a pin already held keeps its reading: a clip goes on from the still's moment)
        g_clockPinT = flclock::WallSec();
    g_clockPin = a != "off";
    g_clockStep = step;
    hud2kit::SetClock(g_clockPin ? &PinnedSec : nullptr);
    talk::box.reads = g_clockPin ? &PinnedSpeechSec : &flclock::SpeechSec; // (the lines of who is talking held with it)
    return std::string("hud2 core clockpin ") + a + (step > 0 ? " " + std::to_string(step) + " s a frame" : std::string());
}
// a ship's standing to the player as HUD 2's model has it (h2::Attitude), the one band of the target card, the list's rows
// and their names' colours (the game's own band: attitude.h); false: unread
static int StandOf(float att) { return attitude::Hostile(att) ? h2::kHostile : attitude::Friendly(att) ? h2::kFriendly : h2::kNeutral; }
static bool CardAttitude(u32 id, int& out)
{
    float att = 0;
    if (!id || !space::AttitudeToPlayer(id, att) || !std::isfinite(att))
        return false;
    out = StandOf(att);
    return true;
}

// WHERE THE SHIP STANDS ILL WITH NO FOE ABOUT, and a mission's objective reached (h2::Situation field, ahead, thrown, reached; the rule:
// h2\h2_situation.h). The field by the system's own files (space::StrictAt: what its field's flags or its zone say), once they are at
// hand (never waited for); what lies ahead by the game's own ray test along the ship's way, real hulls, kAheadS of flight far - only
// while the player flies by hand: what the game or our autopilot steers goes to docks and round rocks by itself. Both at 10 Hz. The
// other two from the game's own voice lines (equiplost.h SaidCount) and from the mission's result
static void PerilsRead(const space::Pilot& pl, h2gamefill::Reads& x)
{
    constexpr float kAheadS = 2.5f, kAheadLeast = 40, kDockMost = 60; // (m/s: slower, a touch does no harm; under three quarters of an engine's 80, docs\game\combat.md: slowed to dock)
    static int field = -1, ahead = -1;
    static u32 ran = 0, thrown = 0, reached = 0, results = 0;
    if (ran != g_slowRuns)
    {
        ran = g_slowRuns;
        field = ahead = -1;
        if (space::SystemZonesReady())
        {
            const std::string why = space::StrictAt(pl.pos);
            field = why.find("mine") != std::string::npos || why.find("gas") != std::string::npos;
        }
        const bool byHand = !views::ApActive() && !pl.lane && !pl.jumping && (pl.op == 19 || pl.op < 0); // (19: free flight; hud2_impl.h ManeuverSlot)
        ahead = 0;
        if (fl::Kinematics kin; byHand && fl::PlayerKinematics(kin))
        {
            const float v = sqrtf(kin.vel[0] * kin.vel[0] + kin.vel[1] * kin.vel[1] + kin.vel[2] * kin.vel[2]);
            if (std::isfinite(v) && v >= kAheadLeast)
            {
                const float to[3] = {kin.pos[0] + kin.vel[0] * kAheadS, kin.pos[1] + kin.vel[1] * kAheadS, kin.pos[2] + kin.vel[2] * kAheadS};
                // (not what the player flies at to dock: a target with a dock, flown at slowly, and what ships fly through - a ring, a gate, a hole, a
                // lane - while it is the first thing on the way; the ring's own collision shapes count by its type. Nor a target that flies on before
                // the ship: followed, it comes nearer no faster than a touch does harm)
                const u32 target = fl::TargetId();
                bool quiet = false;
                if (target && v < kDockMost)
                    for (const space::Contact& c : space::Contacts())
                        quiet = quiet || (c.id == target && c.dock);
                if (fl::Kinematics it; target && !quiet && fl::TargetKinematics(it))
                    quiet = v - (it.vel[0] * kin.vel[0] + it.vel[1] * kin.vel[1] + it.vel[2] * kin.vel[2]) / v < kAheadLeast;
                const float hit = space::RayHitDistance(kin.pos, to, &target, quiet ? 1 : 0);
                space::RayStop first;
                const bool through = hit >= 0 && space::FirstOnRay(kin.pos, to, first) && hit - first.distance < 1 &&
                                     (first.type & (space::kDockingRing | space::kJumpGate | space::kTradelaneRing | space::kAirlockGate | space::kJumpHole));
                ahead = hit >= 0 && !through;
            }
        }
    }
    x.field = field, x.ahead = ahead;
    const auto grew = [](u32 now, u32& was) { return now != std::exchange(was, now) && now; };
    u32 type = 0;
    const u32 result = hostcalls::g.MissionResult ? hostcalls::g.MissionResult(&type) : 0;
    const bool won = grew(result, results) && type == 1, said = grew(equiplost::SaidCount(equiplost::kSaidReached), reached);
    x.thrown = grew(equiplost::SaidCount(equiplost::kSaidThrown), thrown);
    x.reached = won || (said && !g_m.objective.empty()); // (with no mission it is a waypoint of the player's own)
}

// THE OBJECTS THE GAME MARKS ITSELF (indicators.h Read: its records, one an object on the player's scanner, rebuilt each frame): in
// view into Reads::spots, projected here as the target is (hud2_data.cpp ProjectTarget); off the screen the hostile ones and those
// the mission watches into Reads::moreWays, as the game's own edge arrows chose them (0x4F0900: none for a planet, a docking
// ring, a gate or a waypoint's object). `told`: the ids with their mark or arrow here, no second arrow for them. SpotsRead: the last
// read had every record - only then are the game's own marks HUD 2's to hide (hud2.cpp RenderUnderHud); else none of them is ours.
static bool g_spotsRead = false;
bool SpotsRead() { return g_spotsRead; }
// another player's words over the ship, as the game's: "faction - name", the faction left out where it says none
static std::wstring PlayerWords(u32 id)
{
    static const std::wstring none[2] = {text::Ids(0x30386), text::Ids(0x303B8)}; // (the two the game leaves out, 0x4EE260)
    const std::wstring faction = hudinfo::FactionName(id), name = space::SpeakerName(id);
    return faction.empty() || faction == L" " || faction == none[0] || faction == none[1] ? name : faction + L" - " + name;
}
static void ReadSpots(const fl::CameraView& cam, u32 me, h2gamefill::Reads& x, std::vector<u32>& told)
{
    constexpr u32 kShips = 0x7F0000, kNoArrow = space::kPlanet | space::kDockingRing | space::kJumpGate | 0x200; // (0x200: the HUD's waypoint object)
    constexpr float kArrowM = 2500, kNameM = 3000; // (m: the game's arrow is gone there, 0x4F0A9B; its players' names end, 0x4EE697)
    static indicators::Mark rec[indicators::kMaxRecords];
    perf::Scope ps("hud2.core.spots");
    const int n = indicators::Read(rec, indicators::kMaxRecords, &g_spotsRead);
    if (!g_spotsRead)
        return;
    const float Ws = static_cast<float>(fl::ScreenWidth()), Hs = static_cast<float>(fl::ScreenHeight());
    float axes[9] = {};
    const bool haveAxes = fl::FlightScreenAxes(axes);
    for (int i = 0; i < n; ++i)
    {
        const indicators::Mark& m = rec[i];
        const bool ship = (m.flags & kShips) != 0, loot = (m.flags & space::kLoot) != 0, boxed = ship || loot || m.watched;
        // (with no box of its own only a hostile thing near gets anything, its arrow: a planet, a ring, a gate, a waypoint has none, so nothing of it is read)
        if (!m.flags || !m.id || m.id == me || m.objective || !(boxed || (m.distance <= kArrowM && !(m.flags & kNoArrow) && !m.waypoint && !m.player)))
            continue;
        float at[3] = {m.world[0], m.world[1], m.world[2]}, radius = 0, s[3] = {}, e[3] = {}, att = 0;
        hudinfo::ObjectBody(m.id, at, radius); // (not read: the record's own place, the least mark)
        const int stand = loot ? h2::kNeutral : space::AttitudeToPlayer(m.id, att) && std::isfinite(att) ? StandOf(att) : -1;
        // in view: its body on the screen, half its bounding sphere, which is about twice the ship (h2\h2_travel.h MarkLook::body);
        // with no more of it than that outside, a corner of its mark still shows
        const bool ahead = fl::WorldToScreen(at, s);
        float r = 0;
        const float edge[3] = {at[0] + axes[0] * radius, at[1] + axes[3] * radius, at[2] + axes[6] * radius};
        if (ahead && haveAxes && radius > 0 && fl::WorldToScreen(edge, e))
            r = hypotf(e[0] - s[0], e[1] - s[1]);
        const float out = std::isfinite(r) ? 0.5f * r : 0;
        auto within = [&](float by) { return ahead && s[0] >= -by && s[0] <= Ws + by && s[1] >= -by && s[1] <= Hs + by; };
        if (within(boxed ? out : 0))
        {
            if (!boxed)
                continue;
            if (!within(0))
                told.push_back(m.id); // (marked: no edge arrow of its own beside the mark)
            h2gamefill::Reads::SpotRead o;
            o.id = m.id, o.kind = ship ? h2::kSpotShip : loot ? h2::kSpotLoot : h2::kSpotOther, o.att = stand, o.range = m.distance, o.x = s[0], o.y = s[1], o.r = r;
            o.hot = m.hot, o.watched = m.watched, o.player = m.player, o.speaks = commwin::Speaks(m.id);
            if (m.player && m.distance < kNameM)
                o.name = PlayerWords(m.id);
            x.spots.push_back(std::move(o));
            continue;
        }
        if ((m.flags & kNoArrow) || m.waypoint || m.player || !(m.watched || (stand == h2::kHostile && m.distance <= kArrowM)))
            continue;
        if (m.id == g_m.wMarks[indicators::kWayGoal].id) // (the objective names it: its arrow is the objective's, in the waypoint's colour)
        {
            told.push_back(m.id);
            continue;
        }
        h2gamefill::Reads::WayRead w;
        w.kind = m.watched ? h2::kWayMission : h2::kWayHostile, w.id = m.id, w.range = m.distance, w.att = stand, w.speaks = commwin::Speaks(m.id);
        w.angOk = indicators::Bearing(cam.rot, cam.pos, cam.sx, cam.sy, at, w.ang);
        if (m.watched)
            told.push_back(m.id);
        x.moreWays.push_back(std::move(w));
    }
}

// a contact's archetype, 0 none or unread (the frame's memo, space.h)
static u32 ArchOf(u32 id)
{
    for (const space::Contact& c : space::Contacts())
        if (id && c.id == id)
            return c.arch;
    return 0;
}

// the axis `col` of one body (right, up, back: its matrix' columns) in another's frame, as the HUD's model has a direction
// (h2\h2_sphere.h ShipDir: right, up, ahead)
static h2::V3 AxisIn(const float frame[9], const float body[9], int col)
{
    auto dot = [&](int k) { return body[col] * frame[k] + body[3 + col] * frame[3 + k] + body[6 + col] * frame[6 + k]; };
    return {dot(0), dot(1), -dot(2)};
}

// The part the player's ship chose on its target (IObjInspect::get_subtarget, fldll.h): false when not read
static bool ReadSubtarget(void* me, u16& sub)
{
    __try
    {
        const auto get = dll::ObjGetSubtarget.get<dll::ObjGetSubtargetFn>(me);
        return get && get(me, &sub) == 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
// Common.dll's "no sub-object" (?SUBOBJ_ID_NONE@@3GB, as HUD_Target::GetSubTargetName 0x4E49C0 compares it); 0 too, which no
// sub-object has (IObjInspectImpl::get_subtarget_center_of_mass answers "none" for it)
static bool NoPart(u16 sub)
{
    static const u16* none = [] {
        HMODULE c = GetModuleHandleA(dll::kCommon);
        return c ? reinterpret_cast<const u16*>(GetProcAddress(c, "?SUBOBJ_ID_NONE@@3GB")) : nullptr;
    }();
    return !sub || (none && sub == *none);
}
// TARGETINFO's facts of the held target (h2_gamefill.h Reads::targetSub.., h2_model.h Target::sub, scanned, cargo, count, pic),
// each the game's own: the player's ship's subtarget and its equipment's name; what the game's last scan of it found
// (core\game\cargoscan.h: kept as the game's scan made it, never asked here); loot's units and its good's picture (the
// contact's CLoot reads, space.h; the picture as the dealers' rows take it, h2_pics.h Item). The keys that step the part: the
// keymap's, the pad's by the layout flown: LB's (lbmod.h Offer), else a button of the flight's own
static void TargetInfoReads(h2gamefill::Reads& x, u32 target)
{
    x.targetSubRead = x.targetSubPlaced = x.targetScanRead = x.targetScanned = x.targetLootRead = x.targetLoot = x.subKeysRead = x.subPadRead = false;
    x.targetSub = 0, x.targetLootUnits = 0, x.targetLootPic = 0, x.targetSubAt = x.targetSubCount = 0, x.targetSubHealth = 1;
    x.targetSubName.clear(), x.targetCargo.clear(), x.subPrevKey.clear(), x.subNextKey.clear();
    if (g_m.kbm)
    {
        // (the keymap's word with its modifier, CTRL+S / SHIFT+S: hud2_data.cpp RefreshKeys; an unbound command answers what no
        // command answers, gamekeys::Word(-1, 0): none)
        auto key = [](int cmd) {
            const std::wstring k = gamekeys::Word(cmd, 0);
            return k == gamekeys::Word(-1, 0) ? std::wstring() : k;
        };
        x.subKeysRead = true, x.subPrevKey = key(fl::USER_PREV_SUBTARGET), x.subNextKey = key(fl::USER_NEXT_SUBTARGET);
    }
    else
    {
        static lbmod::Offer offer;
        const bool layer = lbmod::view.offer && lbmod::view.offer(offer) && offer.on;
        constexpr presets::Action kActs[3] = {presets::Action::PrevPart, presets::Action::NextPart, presets::Action::WholeShip};
        x.subPadRead = true;
        for (int i = 0; i < 3; ++i)
        {
            h2gamefill::Reads::PartPress& q = x.subPad[i] = {};
            const lbmod::ActRow* const row = lbmod::RowOf(kActs[i]);
            for (const lbmod::Entry& e : offer.entries)
                if (layer && row && e.act == row->act)
                    q = {e.button, offer.modifier, e.press == 1};
            glyphs::Id b;
            int press = 0;
            if (q.glyph < 0 && presets::Find(g_ctx.table, kActs[i], b, press))
                q = {b, -1, press == 1};
        }
    }
    const bool scans = cargoscan::Install(); // (asked every frame: in once the player's ship is in space)
    subtarget::Install();                   // (the game's part keys under HUD 2, subtarget.h)
    if (!target || fl::TargetId() != target)
        return;
    if (void* me = fl::PlayerIObj(); me && ReadSubtarget(me, x.targetSub))
    {
        x.targetSubRead = true;
        if (NoPart(x.targetSub))
            x.targetSub = 0;
        if (static u16 said = 0; x.targetSub != said) // (said on a change only: the part the player stepped to)
            said = x.targetSub, Log("hud2: the player's chosen part of %u: sub-object %u", target, static_cast<unsigned>(x.targetSub));
        // (its place among the parts the game's keys step: read only while one is chosen, whatever the wireframe setting says; at
        // the Slow cadence as the card's bars, and at once for another target or part: a step shows in its frame)
        static struct
        {
            u32 target = 0, run = 0;
            u16 sub = 0;
            bool placed = false;
            int at = 0, count = 0;
            float health = 1;
            std::wstring name;
        } memo;
        if (x.targetSub && (memo.target != target || memo.sub != x.targetSub || memo.run != g_slowRuns))
        {
            perf::Scope ps("hud2.core.subparts");
            memo.target = target, memo.sub = x.targetSub, memo.run = g_slowRuns, memo.placed = false, memo.health = 1, memo.name.clear();
            std::vector<space::SubPart> parts;
            if (space::SubtargetParts(target, parts))
                for (size_t i = 0; i < parts.size(); ++i)
                    if (parts[i].id == x.targetSub)
                    {
                        const space::SubPart& p = parts[i];
                        memo.placed = true, memo.at = static_cast<int>(i), memo.count = static_cast<int>(parts.size()), memo.health = p.health;
                        memo.name = p.group ? text::Ids(p.ids) : hudinfo::EquipName(p.arch);
                        break;
                    }
        }
        // (its number is the game's own where a step chose it: a mod may count its parts another way than space::SubtargetParts)
        int at = memo.at, count = memo.count;
        if (x.targetSub && (subtarget::StoodAt(target, x.targetSub, at, count) || memo.placed))
            x.targetSubPlaced = true, x.targetSubAt = at, x.targetSubCount = count, x.targetSubHealth = memo.health, x.targetSubName = memo.name;
    }
    std::vector<cargoscan::Good> goods;
    if ((x.targetScanRead = scans) && (x.targetScanned = cargoscan::Of(target, goods)))
        for (const cargoscan::Good& g : goods)
            x.targetCargo.push_back({hudinfo::EquipName(g.arch), g.count, h2pics::Item(g.arch)});
    for (const space::Contact& c : space::Contacts()) // (the frame's memo, space.h)
        if (c.id == target)
        {
            x.targetLootRead = true, x.targetLoot = (c.type & space::kLoot) != 0;
            if (x.targetLoot)
                x.targetLootUnits = static_cast<int>(c.lootUnits), x.targetLootPic = c.lootGood ? h2pics::Item(c.lootGood) : 0;
            break;
        }
}

// A contact as its row of the target list shows it (h2_gamefill.h RowRead); one that is not among `all`: its kind unread
static h2gamefill::RowRead RowOf(u32 id, const std::vector<space::Contact>& all)
{
    h2gamefill::RowRead r;
    r.id = id;
    for (const space::Contact& c : all)
        if (c.id == id)
        {
            r.kind = ThingOf(c);
            r.arch = r.kind == h2::kThingPlanet ? 0 : c.arch; // (a planet's file has no mesh to draw: shipshape.h Why::NoMesh)
            const Bars b = BarsOf(c);
            r.bars = b.shown, r.shield = b.shield, r.hull = b.hull, r.fitted = b.fitted;
            if (b.shown && b.fitted && b.shield >= 0) // (what its shield's bar wears: read as often as its bars, RowsRead, so one shot off or changed shows)
            {
                perf::Scope ps("hud2.core.generator");
                r.shieldGen = space::ShieldGeneratorOf(id);
            }
            break;
        }
    return r;
}
// The meters and the icon of every contact `x` names (its threats' ships, the list's filter's, the target), into x.rows: read as often
// as the target card's own bars (Slow's contacts: a contact's card and its row say one thing), one new to the list at once; the rest
// as the last frame had them (g_coreRows; CoreForget)
static struct
{
    std::vector<h2gamefill::RowRead> rows;
    u32 run = 0; // (the Slow they were read at: g_slowRuns)
} g_coreRows;
static void RowsRead(h2gamefill::Reads& x)
{
    perf::Scope ps("hud2.core.rows");
    const bool again = g_coreRows.run != g_slowRuns;
    std::vector<space::Contact> all;
    bool asked = false;
    auto find = [](const std::vector<h2gamefill::RowRead>& in, u32 id) {
        return std::find_if(in.begin(), in.end(), [&](const h2gamefill::RowRead& r) { return r.id == id; });
    };
    auto row = [&](u32 id) {
        if (!id || find(x.rows, id) != x.rows.end())
            return;
        const auto was = find(g_coreRows.rows, id);
        if (!again && was != g_coreRows.rows.end())
            return x.rows.push_back(*was);
        if (!asked)
            all = space::Contacts(), asked = true; // (the frame's memo, space.h)
        x.rows.push_back(RowOf(id, all));
    };
    for (const h2gamefill::Name& n : x.names)
        row(n.id);
    for (const std::vector<h2gamefill::Listed>* of : {&x.listed, &x.allies, &x.near})
        for (const h2gamefill::Listed& l : *of)
            row(l.id);
    row(g_m.target ? g_m.targetId : 0);
    g_coreRows.rows = x.rows, g_coreRows.run = g_slowRuns;
}

// WHO STANDS AT THE LIST'S FOOT AND WHAT WAKES IT (h2\h2_allies.h, h2\h2_wake.h): both rules stepped on the contacts' own scan (Slow, 10 Hz),
// their rows' names, standings and ranges read each frame while they show. Our range and whether it is calm: the frame before's model
static struct
{
    h2::AllyCarry allies;
    std::vector<h2::AllyFight> fights;
    h2::WakeCarry wake;
    std::vector<u32> near;
    bool awake = false;
    u32 run = 0; // (the Slow they were stepped at: g_slowRuns)
} g_foot;
constexpr float kWakeScanM = 20000; // (a centre farther off than this is out of any weapon's range, the largest planet's radius with it)
static void FootReads(h2gamefill::Reads& x)
{
    perf::Scope ps("hud2.core.foot");
    const u32 me = space::PlayerShipId();
    if (g_foot.run != g_slowRuns)
    {
        g_foot.run = g_slowRuns;
        const std::vector<space::Contact> all = space::Contacts();
        std::vector<uint32_t> foes;
        for (const threatmodel::Threat& th : g_threat.threats)
            if (th.id && !th.missile && (th.hostile || th.targets || th.deed || th.firingAt))
                foes.push_back(th.id);
        std::vector<h2::AllyShip> ships;
        hudinfo::Formation form;
        const bool flies = !foes.empty() && hudinfo::PlayerFormation(form);
        const float near = threatrules::ListRange(g_threat.scanRange); // (the threat facts' own: who fights farther off is no ally here)
        for (const space::Contact& c : all)
            if (c.ship && !foes.empty())
                ships.push_back({c.id, c.distance <= near ? c.targetId : 0,c.attitudeAsked && attitude::Hostile(c.attitude), c.health == 0,
                                 flies && std::find(form.members.begin(), form.members.end(), c.id) != form.members.end()});
        g_foot.fights = h2::AlliesStep(x.t, me, ships, foes, g_foot.allies);
        h2::WakeIn in;
        space::Pilot pl;
        in.t = x.t, in.fades = uiopt::Get().hudFade > 0, in.flying = me != 0 && g_reticle.flying;
        in.travel = space::ReadPilot(pl) && (pl.lane || pl.jumping);
        in.calm = g_coreModel.given.scene == h2::kSceneFlight && h2::SitPeace(g_coreModel.given.situation);
        in.pointer = h2game::Hovered("list"), in.filter = x.listFilter;
        in.reach = h2::WeaponsReach(g_coreModel.weapons);
        for (const space::Contact& c : all)
            if (surfacerange::Range r; in.fades && in.reach > 0 && c.id && c.id != me && c.distance < kWakeScanM && ListsAll(c))
                in.objs.push_back({c.id, (hudinfo::SurfaceRange(c.id, r), r.ok) ? r.surface : -1.0f});
        for (const h2::AllyFight& f : g_foot.fights)
            in.foot.push_back(f.id);
        g_foot.awake = h2::WakeStep(in, h2::WakeRule(), g_foot.wake, &g_foot.near);
    }
    const auto listed = [&](u32 id) {
        h2gamefill::Listed l;
        l.id = id, l.name = hudinfo::DisplayName(id), l.attKnown = CardAttitude(id, l.att);
        return l;
    };
    for (const u32 id : g_foot.wake.foot) // (one kept under the pointer after his fight: with no foe named)
    {
        const auto f = std::find_if(g_foot.fights.begin(), g_foot.fights.end(), [&](const h2::AllyFight& a) { return a.id == id; });
        x.allies.push_back(listed(id)), x.allies.back().foe = f != g_foot.fights.end() && f->foe ? hudinfo::DisplayName(f->foe) : std::wstring();
    }
    x.awake = g_foot.awake;
    if (x.awake)
        for (const u32 id : g_foot.near)
        {
            surfacerange::Range r;
            x.near.push_back(listed(id));
            if (hudinfo::SurfaceRange(id, r); r.ok)
                x.near.back().range = r.surface;
        }
}
// `hud2 foot`: the two rules as they stand: our range, each crossing's last, what is in range, who fights whom
std::string FootSay()
{
    const h2::WakeCarry& c = g_foot.wake;
    char b[240];
    snprintf(b, sizeof b, "awake=%d t=%.2f until=%.2f reach=%.0f out=%.0f crossings=%d wakes=%d last=%u %s at %.0f m, t=%.2f\n", g_foot.awake, c.t > -1e299 ? c.t : -1.0, c.until > -1e299 ? c.until : -1.0,
             c.reach, h2::WakeOut(c.reach, h2::WakeRule()), c.crossings, c.wakes, c.lastId, c.lastIn ? "in" : "out", c.lastRange, c.lastAt > -1e299 ? c.lastAt : -1.0);
    std::string s = b;
    for (const h2::WakeCarry::One& o : c.all)
        if (o.range >= 0 && o.range < 2 * c.reach)
            snprintf(b, sizeof b, "near %u %.0f m %s\n", o.id, o.range, o.in ? "in" : "out"), s += b;
    for (const h2::AllyFight& f : g_foot.fights)
        snprintf(b, sizeof b, "ally %u fights %u\n", f.id, f.foe), s += b;
    return s;
}

static bool g_acted = false; // the player did something since the last fill (Acted), kept until a fill takes it
void Acted() { g_acted = true; }

static bool g_hidden = false; // the last frame was a flight's with the HUD hidden: hidden or shown again, at once, no fade and no glide

// The reads h2gamefill needs besides the models and the frame's ranges (g_ranges, the one reader's), once a fill
static void H2Reads(h2gamefill::Reads& x)
{
    g_mode = gamemode::Detect(nullptr, nullptr);
    // (under the game's letterbox, or with the HUD hidden, the flight's scene with `bars`: only the marked rows stand -
    // hud2.cpp RowsOnly, h2::Given::bars - and the frame made for the flight stays)
    // (a Neural Net window's page standing in flight in the window's place, h2_dock.h: the frame is the page's, as docked - the
    // flight's panels stand down under it, one draw a frame: hud2.cpp Render)
    const bool page = (g_mode == gamemode::Mode::Space || g_mode == gamemode::Mode::SpaceUi) && DockDraws() && (h2dock::Shown() || !DockStands()); // (the flight HUD fades out before it, and in after it: hud2.h)
    const bool flight = (g_mode == gamemode::Mode::Space || g_mode == gamemode::Mode::SpaceUi) && !page;
    x.bars = flight && RowsOnly();
    if (const bool was = std::exchange(g_hidden, flight && HudHidden()); flight && was != g_hidden)
        h2game::AtOnce();
    x.scene = flight                                                               ? h2::kSceneFlight
              : page || g_mode == gamemode::Mode::Docked                           ? h2::kSceneDocked
              : g_mode == gamemode::Mode::Menu                                     ? h2::kSceneMenu
                                                                                   : h2::kSceneNone;
    x.W = fl::ScreenWidth(), x.H = fl::ScreenHeight();
    static_assert(int(h2::kViewChase) == threatmodel::Chase && int(h2::kViewCockpit) == threatmodel::Cockpit &&
                      int(h2::kViewTurret) == threatmodel::Turret && int(h2::kViewRear) == threatmodel::Rear && int(h2::kViews) == threatmodel::Other,
                  "h2::View is the game's CameraKind");
    x.view = g_threat.camOk && g_threat.camera >= 0 && g_threat.camera < h2::kViews ? g_threat.camera : h2::kViewChase;
    // (the motion, the numbers and Hit effects from the settings themselves, hudrows::g and uiopt::Get(): g_drawIn's copy is
    // taken in flight alone, so a base's frame read them as at the last flight, or the defaults)
    x.motion = hudrows::g.skinMotion, x.numbers = uiopt::Get().hudNumbers;
    x.flashes = hudrows::g.shield.Flashes(), x.glow = hudrows::g.Glow(), x.flow = hudrows::patternFlow, x.dark = hudrows::darkMode,x.colours = hudrows::colorBlind;
    x.opacity = uiopt::Get().hudOpacity / 100.0f; // (held in its row's range as it is read: core\settings.h Apply, core\ui\hud_rows.h)
    const hudparts::Mask parts = hudrows::Parts();
    x.fade = g_fs.t, x.partsOff = static_cast<int>(parts.off), x.partsClosed = static_cast<int>(parts.closed), x.partsSecond = static_cast<int>(parts.second);
    x.promptShow = uiopt::Get().hudPrompts, x.acted = std::exchange(g_acted, false), x.groupCue = hudrows::g.groupCue;
    x.energyBand = hudrows::g.energyBand, x.commHologram = hudrows::g.commHologram, x.targetRings = hudrows::targetRings;
    for (int i = 0; flight && i < flufaware::State().count && i < kHudFlufMax; ++i)
    {
        const HudFlufWindow& w = flufaware::State().win[i];
        x.over.push_back({w.rect.x0, w.rect.y0, w.rect.x1, w.rect.y1, w.mouse != 0});
    }
    if (flight && x.W > 0 && x.H > 0) // (a mod's own windows stay as the mod made them: room for them the same way)
        for (const modwindows::Window& w : modwindows::Shown())
            for (const ui::Piece& p : w.pieces)
                x.over.push_back({p.x0 / x.W, p.y0 / x.H, p.x1 / x.W, p.y1 / x.H, w.takes});
    if (flight && x.W > 0 && x.H > 0) // (... and the panel our frame stands round, its ground dark: what lies wholly in it goes, h2_frame.cpp Under)
        for (const modwindows::Panel& p : modwindows::Panels())
            if (p.takes && p.shows)
                x.over.push_back({p.x0 / x.W, p.y0 / x.H, p.x1 / x.W, p.y1 / x.H, false, true});
    if (flight && x.W > 0 && x.H > 0) // (our own window over the flight, as drawn last: the trade. Its presses are the frame's own, none a mod's)
        for (const h2game::Box& p : h2menus::Panels())
            x.over.push_back({p.x0 / x.W, p.y0 / x.H, p.x1 / x.W, p.y1 / x.H, false});
    if (!flight && x.W > 0 && x.H > 0) // (a page or a menu: cut away under its panels, h2_game.cpp Draw, and no press of ours there)
        for (const modwindows::Panel& p : modwindows::Panels())
            x.over.push_back({p.x0 / x.W, p.y0 / x.H, p.x1 / x.W, p.y1 / x.H, p.takes});
    x.wake = x.bars ? static_cast<int>(h2::kWakeAll) : static_cast<int>(g_wakeShown); // (what stands under the bars is said now: never asleep)
    x.family = static_cast<int>(glyphs::Current()); // (the pad family the glyphs draw in: h2_buttons.h's buttons)
    x.hudPreset = hudsize::g_preset; // (the frame's one resolve, hudsize::Apply: HUD 2's size steps follow hud_size)
    if (g_clockPin && g_clockStep > 0) // (one step a frame: the model is filled once a frame)
        g_clockPinT += g_clockStep, ++g_clockSteps;
    x.t = HudSec();
    if (x.bars)
        return; // (under the bars the given alone)
    // the game's speed unit (its text 1760, docs\game\hud.md "The interface's text"; h2_gamefill.h Reads::speedUnit), blanks
    // trimmed; read once a session (the resources do not change while the game runs); "" unread: the unit unknown
    {
        static std::wstring unit;
        static bool asked = false;
        if (!asked)
        {
            const std::wstring raw = text::Ids(1760);
            const size_t a = raw.find_first_not_of(L" \t"), b = raw.find_last_not_of(L" \t");
            unit = a == std::wstring::npos ? std::wstring() : raw.substr(a, b - a + 1);
            asked = !unit.empty(); // (not read yet: asked again next frame)
        }
        x.speedUnit = unit;
    }
    x.pace = FlyingNow().pace, x.turn = FlyingNow().turn, x.slide = FlyingNow().slide;
    fl::Kinematics kin;
    const bool haveKin = x.scene == h2::kSceneFlight && fl::PlayerKinematics(kin);
    if (x.scene == h2::kSceneFlight)
    {
        // the game's own colours (exe HudColour*: bytes R G B A; approved 03:40 9 Dec, the game's definitions); a symbol
        // unresolved: unread (the vanilla values, h2_travel.cpp GameColour). Every name's, not the travel marks' alone
        hk::Sym* sym[5] = {&exe::HudColourHostile, &exe::HudColourFriendly, &exe::HudColourNeutral, &exe::HudColourWaypoint, &exe::HudColourGroup};
        for (int i = 0; i < 5; ++i)
            if (sym[i]->ok())
            {
                const u32 v = Mem<u32>(*sym[i]);
                x.gameCol[i] = static_cast<long long>(((v & 0xFFu) << 16) | (v & 0xFF00u) | ((v >> 16) & 0xFFu));
            }
    }
    // where this frame's hits came from (the sphere's hit flash; the situation's rule, h2\h2_situation.h: a hit by an attacker,
    // or a fall): each band's attacker of this frame (threatmodel::Threat hitShield / hitHull > 0, the nearest), its place in
    // the own ship's frame (indicators.h ShipBearing)
    if (haveKin)
        for (int b = 0; b < 2; ++b)
        {
            const threatmodel::Threat* best = nullptr;
            for (const threatmodel::Threat& th : g_threat.threats)
                if ((b ? th.hitHull : th.hitShield) > 0 && (!best || th.dist < best->dist))
                    best = &th;
            if (!best)
                continue;
            float yaw = 0, pitch = 0;
            if (indicators::ShipBearing(kin.rot, kin.pos, best->pos, yaw, pitch))
                x.hitYaw[b] = yaw, x.hitPitch[b] = pitch;
        }
    // the waypoint records' range and their object's attitude (HUD 2's travel marks, h2\h2_travel.h; the target's rule for
    // the attitude, hud2_data.cpp tCol: attitude.h kHostile and its mirror)
    if (x.scene == h2::kSceneFlight && h2game::Stands(h2game::kPartTravel, "travel")) // (read only while the travel marks stand)
    {
        fl::CameraView cam;
        const bool haveCam = fl::ReadCamera(cam);
        g_spotsRead = false;
        const std::vector<space::Contact> all = space::Contacts(); // (the frame's memo, space.h)
        auto attOf = [](u32 id) {
            float att = 0;
            return id && space::AttitudeToPlayer(id, att) ? StandOf(att) : -1;
        };
        for (int i = 0; i < 2; ++i)
        {
            indicators::Mark rec;
            if (!indicators::ReadWay(i, rec))
                continue;
            x.waySpeaks[i] = rec.id && commwin::Speaks(rec.id);
            if (haveKin)
            {
                const float dx = rec.world[0] - kin.pos[0], dy = rec.world[1] - kin.pos[1], dz = rec.world[2] - kin.pos[2];
                x.wayRange[i] = sqrtf(dx * dx + dy * dy + dz * dz);
            }
            x.wayAtt[i] = attOf(rec.id);
            // its object's kind by its contact's type bits (h2::WayObj): a lane ring, gate or hole; a base the player can
            // dock with; any other object; no object (id 0, or not listed): a point in space
            x.wayObj[i] = h2::kObjPoint;
            for (const space::Contact& c : all)
                if (rec.id && c.id == rec.id)
                    x.wayObj[i] = (c.type & (space::kTradelaneRing | space::kJumpGate | space::kJumpHole)) ? h2::kObjLane : c.dock ? h2::kObjBase : h2::kObjOther;
        }
        h2nav::Read(x.t, x); // the navigation line toward one of them (none stands: none, its Step)
        // loot within reach of a look (10 km; the look keeps its own lootRange) and other players' ships (multiplayer:
        // space::Contact::player, never our own ship), the nearest first: on the screen their place, off it their bearing.
        // First what the game marks itself, by its own records (one an object on the player's scanner): the objects in view, and
        // off the screen the hostile ones and those the mission watches (its edge arrows' rule, 0x4F0900)
        if (haveCam)
        {
            const u32 me = space::PlayerShipId();
            std::vector<u32> told;
            ReadSpots(cam, me, x, told);
            std::vector<const space::Contact*> pick;
            for (const space::Contact& c : all)
                if (c.id != me && std::find(told.begin(), told.end(), c.id) == told.end() &&(((c.type & space::kLoot) && c.distance <= 10000) || (c.ship && c.player)))
                    pick.push_back(&c);
            std::sort(pick.begin(), pick.end(), [](const space::Contact* a, const space::Contact* b) { return a->distance < b->distance; });
            const float Ws = static_cast<float>(fl::ScreenWidth()), Hs = static_cast<float>(fl::ScreenHeight());
            int nLoot = 0, nPlayer = 0;
            for (const space::Contact* c : pick)
            {
                const bool loot = (c->type & space::kLoot) != 0;
                if ((loot ? nLoot : nPlayer) >= 8)
                    continue;
                ++(loot ? nLoot : nPlayer);
                h2gamefill::Reads::WayRead w;
                w.kind = loot ? h2::kWayLoot : h2::kWayPlayer, w.id = c->id, w.range = c->distance;
                float s[3] = {};
                if (fl::WorldToScreen(c->pos, s))
                    w.x = s[0], w.y = s[1], w.onScreen = s[0] >= 0 && s[0] <= Ws && s[1] >= 0 && s[1] <= Hs;
                if (!w.onScreen)
                    w.angOk = indicators::Bearing(cam.rot, cam.pos, cam.sx, cam.sy, c->pos, w.ang);
                if (!loot)
                    w.att = attOf(c->id), w.name = space::SpeakerName(c->id), w.mate = mpgroup::ShipInGroup(c->id) ? 1 : 0;
                x.moreWays.push_back(w);
            }
        }
    }
    // the D-pad's four directions as the flight table binds them (their taps): the sub-panel shows whatever sits there
    {
        static const glyphs::Id kDir[4] = {glyphs::DU, glyphs::DR, glyphs::DD, glyphs::DL};
        x.dpadRead = true;
        for (int d = 0; d < 4; ++d)
        {
            const presets::Action a = g_ctx.table.b[kDir[d]].tap;
            x.dpad[d] = static_cast<int>(a);
            const char* w = a == presets::Action::None ? nullptr : presets::ActionWord(a);
            x.dpadWord[d].clear();
            for (const char* c = w; c && *c; ++c)
                x.dpadWord[d] += static_cast<wchar_t>(static_cast<unsigned char>(*c));
        }
    }
    if (x.scene == h2::kSceneFlight) // (the demand: a scan that found something, and waits for an answer)
        x.scanned = patrolscan::Scanned() || h2ask::Demand();
    if (x.scene == h2::kSceneFlight && g_reticle.flying)
    {
        // the middle of the screen (plan_050 unit 8): the game's mouse (the pad moves it too: controller_flight.cpp FlyPlayer),
        // the lead points of this frame and the aim snap (aimlead.h; in cruise, on a lane: unread), worked out here: the game has
        // moved its objects and its camera by now
        static_assert(h2::kLeadOther == aimlead::kOther && h2::kLeadShip == aimlead::kShip && h2::kLeadAsteroid == aimlead::kAsteroid,
                      "h2::LeadClass numbers aimlead::Cls");
        x.cursorX = static_cast<float>(fl::MouseX()), x.cursorY = static_cast<float>(fl::MouseY());
        x.cursorRead = h2menus::Panels().empty(); // (while a window stands over the flight it is the window's and aims at nothing: no marks of the aim, wherever it rests)
        // (the player's mouse flight on: core\game\fl.h MouseFlightOn, the one definition; FLvibed's own steering puts the
        // game's flags back after its call, input.cpp)
        x.mouseFlightOn = fl::MouseFlightOn();
        const aimlead::Frame& aim = aimlead::Now();
        x.leadsRead = x.snapRead = aim.read, x.snapped = aim.snap >= 0;
        for (int i = 0; i < aim.n; ++i)
        {
            const aimlead::Lead& s = aim.lead[i];
            h2gamefill::Reads::LeadRead d;
            d.id = s.id, d.target = s.target, d.cls = static_cast<int>(s.cls), d.sx = s.sx, d.sy = s.sy;
            x.leads.push_back(d);
        }
        x.tailShip = TailShip();
        if (space::Pilot pl; space::ReadPilot(pl))
            x.travel = pl.lane || pl.jumping, PerilsRead(pl, x);
        if (x.view != h2::kViewCockpit)
        {
            const ShipSeen& s = ShipSeenNow();
            x.shipRead = s.ship, x.eyeRead = s.eyeRead;
            std::copy(s.box, s.box + 4, x.shipBox), std::copy(s.eye, s.eye + 3, x.eye);
        }
        if (g_m.target && g_m.targetId)
        {
            x.targetAttKnown = CardAttitude(g_m.targetId, x.targetAtt);
            int by = 0; // (our autopilot's fight on it: its mark, h2::Target::apFocus)
            x.targetApBy = views::ApFocus(by) == g_m.targetId ? by : 0;
            x.targetSpeaks = commwin::Speaks(g_m.targetId); // (as every other object's in view: its spot)
            // its wire view (h2\h2_wire.h): what it is shaped like, and the player's ship as it stands from it
            static space::ObjectShape shape;
            x.targetShape = !uiopt::Get().hudWireframes || !space::ShapeOf(g_m.targetId, shape) ? -1
                            : shape.kind == space::ObjectShape::Ship  ? static_cast<int>(h2::kShapeShip)
                            : shape.kind == space::ObjectShape::Solar ? static_cast<int>(h2::kShapeSolar)
                                                                      : static_cast<int>(h2::kShapeBall);
            x.targetArch = shape.arch, x.targetHurt.clear(), x.targetMounts.clear();
            for (const space::ObjectShape::Mounted& p : shape.mounted)
                x.targetMounts.push_back({p.arch, p.place, p.health, p.armed, p.id});
            for (const space::HurtPart& p : shape.hurt)
                x.targetHurt.push_back({str::Widen(p.name), p.health});
            fl::Kinematics me, it;
            x.targetEye[0] = x.targetEye[1] = x.targetEye[2] = NAN;
            if (x.targetShape >= 0 && fl::TargetId() == g_m.targetId && fl::PlayerKinematics(me) && fl::TargetKinematics(it) &&
                indicators::ShipBearing(it.rot, it.pos, me.pos, x.targetEye[0], x.targetEye[1]))
                x.targetEye[2] = h2::WireRoll(x.targetEye[0], x.targetEye[1], AxisIn(it.rot, me.rot, 0), AxisIn(it.rot, me.rot, 1));
        }
        else
            x.targetShape = -1, x.targetApBy = 0, x.targetSpeaks = false;
        TargetInfoReads(x, g_m.target ? g_m.targetId : 0);
        std::vector<h2gamefill::Name> kept;
        for (const threatmodel::Threat& th : g_threat.threats)
            if (th.ship && !th.missile && th.id)
            {
                h2gamefill::Name n{th.id, {}};
                for (const h2gamefill::Name& c : g_coreNames)
                    if (c.id == th.id)
                        n.name = c.name;
                if (n.name.empty())
                    n.name = hudinfo::DisplayName(th.id);
                kept.push_back(n);
                n.attKnown = CardAttitude(th.id, n.att); // (read every frame: its name's colour)
                x.names.push_back(n);
            }
        g_coreNames = std::move(kept);
        // the contact list's filter, picked: its rows as the old list fills them (hud2_click.cpp FillList, g_m.threats while
        // g_m.list), each one's attitude asked (the target's rule above)
        x.listOn = g_m.list;
        x.listFilter = g_m.list ? std::clamp(g_m.listFilter, 0, 4) : h2::kFilterNone;
        if (g_m.list)
            for (int i = 0; i < g_m.nThreats && i < static_cast<int>(std::size(g_m.threats)); ++i)
                if (const u32 id = g_m.threats[i].id)
                {
                    h2gamefill::Listed l;
                    l.id = id, l.name = g_m.threats[i].name;
                    l.attKnown = CardAttitude(id, l.att);
                    x.listed.push_back(l);
                }
        FootReads(x);
        RowsRead(x);
        // (under the pointer no row of the list awake in calm changes, h2\h2_wake.h: the order it stood in)
        static std::vector<u32> order;
        if (!x.awake || !h2game::Hovered("list"))
            contactlist::Rows(order);
        x.order = order;
        const u32 me = space::PlayerShipId();
        space::GunReachRead reach;
        x.ourReach = me && space::GunReach(me, reach) ? reach.Reach() : 0;
        x.launchersRead = me != 0;
        // the mounts by their sub-object ids: each one's munition and launcher kind here, its name and groups from the weapon
        // list's read (hudinfo::Weapons, its own cache), the droppers' munitions (h2gamefill joins the reticle's facts to them)
        for (const space::Weapon& w : me ? space::PlayerWeapons() : std::vector<space::Weapon>())
        {
            h2gamefill::MountRead mr;
            mr.sub = w.subObj, mr.launcher = w.homing || w.cruiseDisruptor, mr.munition = hudinfo::EquipName(w.ammoArch);
            mr.refire = w.refire, mr.elapsed = w.elapsed, mr.health = w.health; // (h2_gamefill.h Fill: the gun's h2::Gun::health)
            x.mounts.push_back(mr);
            if (!mr.launcher)
                continue;
            h2gamefill::LauncherRead l;
            l.munition = mr.munition, l.sub = w.subObj, l.health = w.health, l.homing = w.homing;
            l.locked = g_m.locked && w.homing && hudinfo::MissileLock(w.subObj) >= 1.0f; // (the line under its icon: h2_middle.cpp)
            l.kind = w.cruiseDisruptor ? h2::kLaunchDisruptor : _strnicmp(w.hardpoint, "HpTorpedo", 9) == 0 ? h2::kLaunchTorpedo : h2::kLaunchMissile;
            l.ammo = w.ammo, l.reach = w.seekerRange;
            const bool done = w.refire <= 0 || w.elapsed >= w.refire;
            l.ready = done && w.ammo > 0;
            l.refire = w.refire, l.elapsed = w.elapsed;
            x.launchers.push_back(l);
        }
        if (me)
        {
            for (const hudinfo::WeaponInfo& wi : hudinfo::Weapons())
                for (h2gamefill::MountRead& mr : x.mounts)
                    if (wi.sub && mr.sub == wi.sub)
                        mr.name = wi.name, mr.groups = wi.groups;
            // (the supplies' pictures: the nanobots and batteries the game names, what the first mounted droppers throw)
            h2pics::Supply(0, exe::NanobotArch.ok() ? Mem<u32>(exe::NanobotArch) : 0);
            h2pics::Supply(1, exe::BatteryArch.ok() ? Mem<u32>(exe::BatteryArch) : 0);
            space::Weapon drop[4];
            for (const bool mines : {true, false})
            {
                const int nd = space::PlayerDroppers(mines, drop, 4);
                if (nd > 0)
                    h2pics::Supply(mines ? 3 : 2, drop[0].ammoArch);
                for (int i = 0; i < nd; ++i)
                {
                    h2gamefill::MountRead mr;
                    mr.sub = drop[i].subObj, mr.munition = hudinfo::EquipName(drop[i].ammoArch), mr.health = drop[i].health;
                    mr.refire = drop[i].refire, mr.elapsed = drop[i].elapsed;
                    x.mounts.push_back(mr);
                }
            }
        }
    }
}

// The game's hover help in flight (docs\game\ui.md "The hover help"): the ToolTip's text and, under it, the Rollover's long hint.
// It stands where the pointer was as the game placed its box (OW 1287 "right of the cursor"), and goes to the pointer only when
// the game places the box again (another text or place).
static struct
{
    u32 ctl[2] = {};     // the ToolTip, the Rollover
    bool hidden[2] = {}; // ... off for this UI pass
    bool read = false;   // read for the picture being drawn (HelpUnder to HelpBack)
    bool filled = false; // a frame of ours was filled since the last HelpUnder: by the picture, however many updates fell between
    std::wstring text;   // "" none shown
    float box[2] = {};   // the game's place of it (px)
    float x = 0, y = 0;  // the pointer then (shares of the screen)
} g_help;

void HelpUnder(bool take)
{
    HelpBack(); // (a frame whose overlay never came)
    const bool drawn = std::exchange(g_help.filled, false); // (no frame of ours in the last picture: the game's stays)
    const float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    std::wstring text;
    float box[2] = {};
    // (Letterboxed is the game's own test in both draws, 0x41A3E0: under it the game shows no help, so neither do we)
    if (!take || Letterboxed() || !drawn || !(W > 0 && H > 0))
        return void(g_help.text.clear());
    static const char* const kNames[2] = {"ToolTip", "Rollover"};
    for (int i = 0; i < 2; ++i)
    {
        u32& ctl = g_help.ctl[i];
        hk::Sym& vt = i ? exe::VtRollover : exe::VtToolTip;
        u32 v = 0;
        auto is = [&] { return ctl && winplates::R32(ctl, v) && vt.is(v) && winplates::NameIs(ctl, kNames[i]); };
        if (!is())
            ctl = static_cast<u32>(ui::FindControl(kNames[i]));
        u8 state = 0;
        std::wstring s;
        float at[2] = {};
        // (the game draws neither with its option 6 off, nor the ToolTip with 19 off: docs\game\ui.md "The option table")
        if (!is() || fl::GameOption(6) == 0 || (i == 0 && fl::GameOption(19) == 0) || !skinover::HelpNow(ctl, s, at[0], at[1]) ||
            !winplates::R8(ctl + 0x6C, state) || !winplates::W8(ctl + 0x6C, static_cast<u8>(state & ~2)))
            continue;
        g_help.hidden[i] = true;
        if (text.empty())
            text = s, box[0] = at[0], box[1] = at[1];
        else
            text += L"\n" + s;
    }
    if (!text.empty() && (text != g_help.text || box[0] != g_help.box[0] || box[1] != g_help.box[1]))
        g_help.box[0] = box[0], g_help.box[1] = box[1], g_help.x = fl::MouseX() / W, g_help.y = fl::MouseY() / H;
    g_help.text.swap(text), g_help.read = true;
}

void HelpBack()
{
    g_help.read = false;
    for (int i = 0; i < 2; ++i)
    {
        u8 state = 0;
        if (g_help.hidden[i] && winplates::NameIs(g_help.ctl[i], i ? "Rollover" : "ToolTip") && winplates::R8(g_help.ctl[i] + 0x6C, state) &&
            (state & 3) == 1)
            winplates::W8(g_help.ctl[i] + 0x6C, static_cast<u8>(state | 2));
        g_help.hidden[i] = false;
    }
}

// The Neural Net's windows' buttons for the player at the mouse (h2\h2_edges_model.h NnWindow), from the game's own box: one a
// window it has a button for, its picture as the button wears it, its key as bound; none read: the panel keeps its chip. Read
// when the box was looked for again or the keymap changed, kept between. `hover`: which of the panel's boxes is under the
// game's pointer (the last frame's, in drawing order), its help the button's own hint
static_assert(h2::kNnWindows == nntabs::kSinglePlayerTabs && kHotNnCount == h2::kNnWindows, "the Neural Net's windows are the game's");
static void NnWindowsFill(int hover, h2::Model& out)
{
    h2::NeuralNet& n = out.edges.nn;
    n.windows.clear(), n.hover.SetNone();
    if (out.given.scene != h2::kSceneFlight || !g_m.kbm)
        return;
    static std::vector<h2::NnWindow> kept;
    static u32 looks = 0, keys = 0;
    u32 ctl[h2::kNnWindows];
    for (int i = 0; i < h2::kNnWindows; ++i)
        ctl[i] = nnwin::BoxButton(nntabs::kTabs[i].cmd);
    if (const u32 l = nnwin::BoxLooks(), k = gamekeys::Changed(); l != looks || k != keys)
    {
        looks = l, keys = k, kept.clear();
        for (int i = 0; i < h2::kNnWindows; ++i)
        {
            if (!ctl[i])
                continue;
            h2::NnWindow w;
            w.tab.Set(i), w.word.Set(h2::NnTabWord(i)), w.key.glyph.SetNone();
            h2edgesfill::Line(w.key.key, gamekeys::Word(nntabs::kTabs[i].cmd, 0));
            if (std::string pic = baseinfo::ButtonPicture(ctl[i]); !pic.empty())
                w.icon.Set(std::move(pic));
            else
                w.icon.SetNone();
            kept.push_back(std::move(w));
        }
    }
    n.windows = kept;
    h2game::Box b[kHotNnCount];
    if (hover < 0 || hover >= h2game::Boxes(h2::ActionKind::NnWindow, b, kHotNnCount))
        return;
    n.hover.Set(static_cast<int>(b[hover].subject));
    h2edgesfill::HelpUnder(baseinfo::HintText(ctl[std::min<u32>(b[hover].subject, h2::kNnWindows - 1)]), b[hover].x0, b[hover].x1, b[hover].y1, out);
}

// (after the rows' fills: their own button's help stands)
static void HelpFill(h2::Tooltip& t)
{
    if (!t.text.IsUnknown() || !g_help.read)
        return; // (not read for this picture: unknown)
    if (g_help.text.empty())
        return t.text.SetNone(), t.x.SetNone(), t.y.SetNone();
    t.text.Set(g_help.text), t.x.Set(g_help.x), t.y.Set(g_help.y);
}

// What another player asks for (core\game\mpgroup.h): a short notice each, who and what, under the ones that answer the player's own presses, and
// the Neural Net's title word. Where the player is at the keys, the one that opens the GROUP window; a controller has no button of its own for it
static void RequestsFill(h2::Model& model)
{
    static std::vector<mpgroup::Request> open;
    static std::vector<mpgroup::Player> who; // (each one's asker, as far as his ship says)
    static u32 ran = 0;
    if (model.given.scene != h2::kSceneFlight)
        return;
    if (ran != g_slowRuns)
    {
        ran = g_slowRuns, open = mpgroup::Open(3), who.clear();
        for (const mpgroup::Request& r : open)
            who.push_back(mpgroup::Known(r.from, r.ship));
    }
    model.edges.nn.request.Set(!open.empty());
    const h2::GameColours& colours = model.travel.colours;
    for (size_t i = 0; i < open.size(); ++i)
    {
        const mpgroup::Request& r = open[i];
        h2::ShortNote s;
        s.kind.Set(r.Trade() ? h2::kAlertTrade : h2::kAlertInvite), s.left.Set(r.left);
        h2edgesfill::Line(s.detail, r.name), s.detailRgb = h2::PlayerRgb(colours, who[i]), s.wordRgb = r.Trade() ? 0 : h2::GroupRgb(colours);
        s.icon.Set(std::string("DATA\\") + h2::RequestPicture(r.Trade()));
        s.key.glyph.SetNone(), h2edgesfill::Line(s.key.key, g_m.kbm ? gamekeys::Word(nntabs::kCmdGroup, 0) : std::wstring());
        model.edges.notes.push_back(std::move(s));
    }
}

// the top left and the edges' facts (plan_050 unit 10, h2_edgesfill.h) after the model's fill: the alert cards' kinds as
// their Alert calls said them (hud2_data.h AlertKinds)
static void EdgesFill(h2::Model& model)
{
    int kinds[3];
    AlertKinds(kinds);
    h2edgesfill::Fill(g_m, kinds, model, g_fs.ctx.modal);
    RequestsFill(model);
    model.edges.mods.clear();
    if (model.given.scene == h2::kSceneFlight)
        for (const modwindows::Alert* a : modwindows::TakeAlerts()) // (a mod's own alert: its control's name, its own picture)
        {
            h2::ModWarning w;
            w.name.Set(str::Widen(modwindows::Words(a->name))), w.icon.Set(a->picture);
            w.since.Set(static_cast<float>(flclock::WallSec() - a->onAt));
            if (a->tint >= 0) // (the colour the game's draw adds: modwindows.h DrawTint)
                w.tint.Set(static_cast<uint32_t>(a->tint));
            model.edges.mods.push_back(std::move(w));
            model.given.wake |= static_cast<int>(h2::kWakeNav); // (the Neural Net panel carries it: never asleep while it lasts)
        }
    h2manfill::Fill(g_m, HostHotHovered() - kHotMan, model);
    NnWindowsFill(HostHotHovered() - kHotNn, model);
    HelpFill(model.edges.tip);
    perf::Scope ps("hud2.core.threats");
    h2threatsfill::Fill(g_threat, model);
}

// The sensor-range cue's reads (h2\h2_sense.h). On the rule's beat (1.5 s,
// h2game::SenseWants) every object as the rule sees them (SenseIn); between beats only the cue's subject, for its place
// (none showing: nothing read) - the ships, players, solars (stations, planets, moons, docking
// rings, gates, holes, lane rings, airlocks: targetable) and loot within 20 km, each with its centre distance
// (space::Contact::distance), and for those inside the game's own "near" (the scanner's range as CEScanner reports it,
// threatmodel::Model::scanRange; 14 000 m for the solars) its name as the list shows it (hudinfo::DisplayName; a solar the
// game calls Unknown flagged, hudinfo::Undiscovered), its attitude (StandOf), a
// waypoint's object, its group (one faction: hudinfo::FactionName - the formation leader of another ship is not read), its
// place on the screen or its bearing off it, and its direction round the own ship (as the hit flash's: fl.h Kinematics)
static void SenseReads(const h2::Model& m, h2::SenseIn& in)
{
    in = h2::SenseIn();
    in.t = m.given.t, in.situation = m.given.situation;
    in.flying = m.given.scene == h2::kSceneFlight && g_reticle.flying;
    if (!in.flying)
        return;
    uint32_t subject = 0;
    const bool full = h2game::SenseWants(in.t, subject);
    space::Pilot pl;
    if (space::ReadPilot(pl))
        in.travel = pl.lane || pl.jumping, in.cruise = pl.cruise;
    in.scan = g_threat.scanRange > 0 && std::isfinite(g_threat.scanRange) ? g_threat.scanRange : 0;
    if (!full && !subject)
        return; // (between beats, no cue: the rule reads nothing)
    fl::Kinematics kin;
    const bool haveKin = fl::PlayerKinematics(kin);
    fl::CameraView cam;
    const bool haveCam = fl::ReadCamera(cam);
    const float Ws = static_cast<float>(fl::ScreenWidth()), Hs = static_cast<float>(fl::ScreenHeight());
    const u32 me = space::PlayerShipId();
    constexpr u32 kSolar = space::kStation | space::kPlanet | space::kMoon | space::kDockingRing | space::kJumpGate | space::kJumpHole |
                           space::kTradelaneRing | space::kAirlockGate;
    const h2::SenseRule rule; // (the game's "near" by kind: h2::SenseNear)
    for (const space::Contact& c : space::Contacts())
    {
        if (!c.id || c.id == me || (!full && c.id != subject))
            continue;
        h2::SenseObj o;
        o.id = c.id, o.range = c.distance;
        if (c.ship)
            o.kind = c.player ? h2::kSensePlayer : h2::kSenseShip;
        else if (c.type & space::kLoot)
            o.kind = h2::kSenseLoot;
        else if ((c.type & kSolar) && c.targetable)
            o.kind = h2::kSenseSolar;
        else
            continue;
        if (o.kind != h2::kSensePlayer && c.distance > 20000)
            continue; // (nearest first, but players any range: read on)
        if (o.kind == h2::kSenseLoot && in.cruise)
            continue; // (no loot cue at speed: design 1.2)
        const bool near = h2::SenseNear(o, in.scan, rule);
        if (near || c.id == subject) // (the cue's subject read wherever it is: its bracket follows it to the cue's end)
        {
            o.name = hudinfo::DisplayName(c.id);
            if (o.kind == h2::kSenseSolar)
            {
                // (fails closed: named only when the game's test says known now AND the list's cached name, re-read each
                // second, has caught up - a discovery's frame read "Unknown Planet" from the cache, run s2 9 Dec)
                const std::wstring own = space::SpeakerName(c.id);
                o.unknown = hudinfo::Undiscovered(c.id) || own.empty() || o.name != own;
            }
            float att = 0;
            if (o.kind == h2::kSenseLoot)
                o.attitude = h2::kNeutral;
            else if (space::AttitudeToPlayer(c.id, att))
                o.attitude = StandOf(att);
            o.waypoint = c.id == g_m.wMarks[0].id || c.id == g_m.wMarks[1].id; // (c.id never 0; the ids: hud2_data.cpp ProjectWaypoints)
            if (o.kind == h2::kSenseShip)
            {
                const std::wstring f = hudinfo::FactionName(c.id);
                uint32_t hsh = 2166136261u;
                for (wchar_t ch : f)
                    hsh = (hsh ^ static_cast<uint32_t>(ch)) * 16777619u;
                o.group = f.empty() ? 0 : (hsh ? hsh : 1), o.groupName = f;
            }
            float s[3] = {};
            if (haveCam && fl::WorldToScreen(c.pos, s) && s[2] > 0 && s[0] >= 0 && s[0] <= Ws && s[1] >= 0 && s[1] <= Hs && Ws > 0 && Hs > 0)
                o.x = s[0] / Ws, o.y = s[1] / Hs;
            else if (haveCam)
            {
                float ang = 0;
                if (indicators::Bearing(cam.rot, cam.pos, cam.sx, cam.sy, c.pos, ang))
                    o.ang = ang;
            }
            float yaw = 0, pitch = 0;
            if (haveKin && indicators::ShipBearing(kin.rot, kin.pos, c.pos, yaw, pitch))
                o.yaw = yaw, o.pitch = pitch;
        }
        in.objs.push_back(o);
        if (!full)
            break; // (the subject found)
    }
}

// The maneuver whose button says what the autopilot's order would do; the autopilot's own for an attack and for taking the order back.
static int OrderOp(apmode::Mode does)
{
    switch (does)
    {
    case apmode::Mode::Dock: return ai::OpDock;
    case apmode::Mode::Escort: return ai::OpFormation;
    case apmode::Mode::Goto: return ai::OpGoto;
    default: return h2::kManAutopilot;
    }
}

// The pictures of the pad's LB actions, each the game's own button's for the same thing: the target panel's scan and comm
// buttons (HUD_Target's Create, Freelancer.exe 0x4E0EE0: FlControls by name, there while its panel is hidden; 0x4E1325 and
// 0x4E13D4 name each one's model, the only one it ever has), read once; formation's and the autopilot's as the maneuver row has
// them (h2_manfill.h Picture), and the autopilot's order by what it would do (OrderOp). The other actions have no button
// (h2\h2_lb.cpp ButtonAct). From when the pad offers them, before the layer shows: a
// picture is made on the worker's turn, and one asked for as LB goes down came seconds late after a start
static const h2::Fact<std::string>* LbIcons(const lbmod::Offer* offer)
{
    static h2::Fact<std::string> icons[lbmod::kActs];
    auto at = [](lbmod::Act a) -> h2::Fact<std::string>& { return icons[static_cast<int>(a)]; };
    static const struct
    {
        lbmod::Act act;
        const char* control;
    } kButtons[] = {{lbmod::Act::Scan, "TargetScanButton"}, {lbmod::Act::Comms, "TargetCommButton"}};
    static bool first = true;
    if (first)
    {
        first = false;
        for (h2::Fact<std::string>& f : icons)
            f.SetNone();
        for (const auto& b : kButtons)
            at(b.act).Clear();
    }
    if (!offer || !offer->on)
        return icons;
    h2manfill::Picture(ai::OpFormation, at(lbmod::Act::Formation));
    h2manfill::Picture(h2::kManAutopilot, at(lbmod::Act::Goals));
    for (const lbmod::Entry& e : offer->entries)
        if (e.act == lbmod::Act::Order)
            h2manfill::Picture(OrderOp(e.does), at(e.act));
    static double next = 0; // (one not there is looked for once a second, not each frame: a walk of the game's controls)
    const double now = flclock::WallSec();
    if (now < next)
        return icons;
    next = now + 1;
    for (const auto& b : kButtons)
        if (at(b.act).IsUnknown())
            if (const std::string path = baseinfo::ButtonPicture(uiclick::Find(b.control)); !path.empty())
                at(b.act).Set(path);
    return icons;
}

// THE fill of the frame's model: in flight whole; docked the given and the page's windows (h2_dock.h; none: no page stands);
// elsewhere the given alone
static uint32_t g_subsServed = 0;
uint32_t SubsServed() { return g_subsServed; }

void CoreFrame()
{
    const bool kept = g_filledAt != 0; // (a model since the last CoreForget)
    g_filledAt = g_frames, g_help.filled = true;
    h2gamefill::Reads x;
    H2Reads(x);
    // a Neural Net window of the game's opens in flight: the ship's reads stop with its first frame, so the HUD goes as it last
    // stood (hud_transition; the clock, the light and the subtitles alone move on: the old HUD's step held its model the same way).
    // Gone out, it holds no model: an empty one, with the subtitles, until the window closes
    static bool flown = false; // (the model is a flight's, whole)
    h2::Given& was = g_coreModel.given;
    if (kept && flown && x.fade > 0 && x.fade < 1 && x.scene == h2::kSceneFlight && !x.bars && !g_reticle.flying && x.W == was.W && x.H == was.H)
    {
        was.t = x.t, was.fade = x.fade, was.opacity = x.opacity, was.partsOff = x.partsOff, was.partsClosed = x.partsClosed, was.partsSecond = x.partsSecond,was.over = x.over;
        g_subsServed = h2subsfill::Fill(subsbox::board, flclock::SpeechSec() - subsbox::board.at, g_coreModel);
        return;
    }
    flown = x.scene == h2::kSceneFlight && !x.bars && g_reticle.flying;
    h2gamefill::Fill(g_m, g_reticle, g_threat, g_ranges, x, g_coreArrivals, g_coreModel);
    // the subtitles, in every scene and under the letterbox too (the module's board of the frame before: core\ui\subsbox.h)
    g_subsServed = h2subsfill::Fill(subsbox::board, flclock::SpeechSec() - subsbox::board.at, g_coreModel);
    if (x.scene != h2::kSceneFlight)
    {
        h2dock::Fill(g_coreModel, views::DevicePad(), x.family);
        if (x.scene == h2::kSceneDocked && fl::PlayerBase()) // (the rooms: a page over the scene, a menu or a question stands in its place, as the game's own windows do)
            h2gamefin::Banner(x.t, h2dock::OverScene() || h2menus::Due() || h2ask::Due(), g_coreFin, g_coreModel);
        if (talk::box.page) // (who speaks, in the flight's own drawer; the head with it, while the game has one)
        {
            h2talkfill::Fill(talk::box, g_coreModel);
            if (talk::box.core)
                h2head::Fill(g_coreModel, true);
        }
        return;
    }
    // under the game's letterbox, or with the HUD hidden, only the marked rows stand (hud2_presets.md 1.4; h2\h2_elements.h
    // Row::bars), each while its facts are filled here, and of the ship nothing is read but its
    // archetype (the client's copy, as the frame made ahead of the flight reads it: h2_game.cpp) and the house it wears: the
    // frame made under the bars is made in the flight's house (h2_frame.cpp SetupKey), so a session's first launch does not
    // make it again when the bars end (the own ship's facts are not read under the bars: no ship key, the base's house)
    // The lines none with Subtitles off (the board's size 0): nothing is left then but the box the player types into (OW 2257)
    if (g_coreModel.given.bars)
    {
        if (const u32 ship = baseinfo::ShipArch())
            g_coreModel.own.shipKey.Set(ship);
        const bool subs = subsbox::board.size > 0;
        if (talk::box.core) // (hidden: the typing box, the line spoken to the player and its speaker's head; under the letterbox the
        {                   // subtitles draw that line and the game its window: hud2.cpp Publish)
            h2gamefin::Update(g_m, g_reticle, x.t, g_coreFin, g_coreModel);
            if (subs)
                h2talkfill::Fill(talk::box, g_coreModel);
            h2head::Fill(g_coreModel, true);
        }
        if (talk::box.nnCore && subs)
            h2talkfill::FillNn(talk::box, g_coreModel);
        if (h2::NnSaid& said = g_coreModel.edges.nn.said; !said.text.Has())
            said = h2::NnSaid(); // (none said: the panel's facts all unknown, so it does not stand)
        // (docked: the base's owner's, as its pages wear it - the menus over a room and over a page look alike)
        const std::string owner = baseinfo::Docked() && dealers::Base() ? gamedata::Base(dealers::Base()).owner : std::string();
        return h2game::HouseFill(g_coreModel, owner.empty() ? nullptr : &owner);
    }
    EdgesFill(g_coreModel);
    // the torpedo row's key: the binding as made (the old row moves a keyboard key into its text: torpedoBtn empty there)
    h2gamefill::Bind(g_coreModel.input.torpedo, g_torpedoBind);
    h2gamefin::Update(g_m, g_reticle, x.t, g_coreFin, g_coreModel);
    h2game::RulesFill(g_coreModel); // (HUD 2's own rules, the bench's one call too: the situation, the good, each warning's time held; h2\h2_rules.h)
    {
        static h2::SenseIn senseIn; // (the sensor-range cue)
        SenseReads(g_coreModel, senseIn);
        h2game::SenseFill(g_coreModel, senseIn);
    }
    if (const u32 arch = g_coreModel.edges.nn.protect.Has() ? ArchOf(ProtectShip()) : 0)
        g_coreModel.edges.nn.protectArch.Set(arch);
    if (const std::wstring name = g_coreModel.edges.nn.protect.Has() ? hudinfo::DisplayName(ProtectShip()) : std::wstring(); !name.empty())
        g_coreModel.edges.nn.protectName.Set(name); // (whose hull it is: no bar without it)
    else
        g_coreModel.edges.nn.protectName.SetNone();
    // who is talking: the subtitles' posted lines at the frame's clock (the rows off, none handed in: the subtitles draw
    // their lines again), and the head of who speaks to the player, lines or not
    const bool talkOn = TalkOn();
    if (talkOn)
        h2talkfill::Fill(talk::box, g_coreModel);
    else
        talk::Clear(talk::box), g_coreModel.edges.chat.clear(), g_coreModel.edges.spoken.clear();
    h2head::Fill(g_coreModel, talkOn);
    // the Neural Net's line, its panel's while the panel stands (core\ui\talk.h Box::nnCore: hud2.cpp Publish); else none here
    // (the subtitles draw it in their column, display.cpp Update hands a live one back)
    if (talk::box.nnCore)
        h2talkfill::FillNn(talk::box, g_coreModel);
    else
    {
        h2::NnSaid& said = g_coreModel.edges.nn.said;
        said.text.SetNone(), said.severity.SetNone(), said.age.SetNone(), said.live.SetNone();
    }
    h2game::HouseFill(g_coreModel); // (the house the frame wears: hud_house over the flown ship's)
    // the pad's LB layer (plan_050 unit 11, h2_lbfill.h): what the pad publishes; a view not published stays unknown
    static lbmod::Offer lbOffer;
    static lbmod::PickerView lbPicker;
    static lbmod::GoalView lbGoals;
    h2lbfill::Views lbv;
    if (lbmod::view.offer)
        lbmod::view.offer(lbOffer), lbv.offer = &lbOffer;
    if (lbmod::view.picker)
        lbmod::view.picker(lbPicker), lbv.picker = &lbPicker;
    if (lbmod::view.goals)
        lbmod::view.goals(lbGoals), lbv.goals = &lbGoals;
    lbv.icons = LbIcons(lbv.offer);
    h2lbfill::Fill(lbv, g_m, g_coreModel.pad);
    // the weapon groups' editor (core\ui\padboxes.h): the weapons box's drawer, so that box stands while it is open, turned off or closed by the player or not
    static padboxes::GroupsView groups;
    const bool edits = padboxes::view.groups && padboxes::view.groups(groups);
    h2lbfill::Fill(edits ? &groups : nullptr, glyphs::Menu(glyphs::A), glyphs::Menu(glyphs::B), g_coreModel.pad.groupEdit);
    if (edits)
        for (int* mask : {&g_coreModel.given.partsOff, &g_coreModel.given.partsClosed})
            *mask &= ~static_cast<int>(hudparts::Bit("guns"));
    // the shown names' own colours (a character's identifying colour kept on every panel: h2_model.h NameRgb; the
    // subtitles' speaker table through core\ui\talk.h ownColour; none without it)
    h2::Model& cm = g_coreModel;
    cm.characters.clear();
    auto own = [&](const h2::Fact<std::wstring>& name, const h2::Fact<int>& att) {
        uint32_t rgb = 0;
        if (!talk::ownColour || !name.Has() || name.v.empty())
            return;
        for (const h2::Character& c : cm.characters)
            if (c.name.v == name.v)
                return;
        if (!talk::ownColour(name.v, att.Has() && att.v == h2::kHostile, rgb))
            return;
        h2::Character c;
        c.name.Set(name.v), c.rgb.Set(rgb & 0xFFFFFFu);
        cm.characters.push_back(c);
    };
    own(cm.target.name, cm.target.attitude);
    h2::EachRow(cm, [&](const h2::Contact& r) { own(r.name, r.attitude); });
    own(cm.sense.name, cm.sense.attitude);
    for (const h2::PickRow& r : cm.pad.picker.rows)
        own(r.name, r.attitude);
}

void FrameBegins() { ++g_frames; }
uint32_t FrameNo() { return g_frames; }

const ShipSeen& ShipSeenNow()
{
    static ShipSeen s;
    static u32 at = 0;
    if (at != g_frames)
        at = g_frames, s = ShipSeenRead();
    return s;
}
ShipSeen ShipSeenRead()
{
    ShipSeen s;
    // its box: its physical sphere (fl::PlayerSphere) through the current camera (fl.cpp WorldToScreen: px = cx + sx * x / depth,
    // so the radius r at that depth is |sx| r / depth across, |sy| r / depth down); a centre the call gives far from the ship's own
    // position is not trusted (the ship's position, unread: no box)
    fl::Kinematics me;
    fl::CameraView cam;
    float r = 0, c[3] = {}, p[3] = {};
    if (!fl::PlayerKinematics(me) || !fl::PlayerSphere(r, c) || !fl::ReadCamera(cam))
        return s;
    const float dx = c[0] - me.pos[0], dy = c[1] - me.pos[1], dz = c[2] - me.pos[2];
    const float* mid = dx * dx + dy * dy + dz * dz <= 4 * r * r ? c : me.pos;
    if (fl::WorldToScreen(mid, p) && p[2] > 1e-3f)
    {
        const float hw = fabsf(cam.sx) * r / p[2], hh = fabsf(cam.sy) * r / p[2];
        s.ship = true, s.depth = p[2], s.sx = fabsf(cam.sx);
        s.box[0] = p[0] - hw, s.box[1] = p[1] - hh, s.box[2] = p[0] + hw, s.box[3] = p[1] + hh;
    }
    // (how the camera sees it: the camera's place and its screen's right and up, in the ship's frame; its view's axis too)
    s.eyeRead = indicators::ShipBearing(me.rot, me.pos, cam.pos, s.eye[0], s.eye[1]);
    if (s.eyeRead)
        s.eye[2] = h2::EyeRoll(s.eye[0], s.eye[1], AxisIn(me.rot, cam.rot, 0), AxisIn(me.rot, cam.rot, 1)), s.view = AxisIn(me.rot, cam.rot, 2);
    return s;
}

// TEST ONLY `hud2 model`: the model the last frame was drawn from, as its text (h2\h2_text.h); nothing is read of the game
// for it, and nothing kept changes. No frame drawn from one (the classic HUD, nothing rendered, no page open): it says so. Asked
// after every stepped frame by the bench's live adapter (tools\bench\engine\live_model.ps1) and by the held worlds
// (tools\bench\worldface.cpp). The text ends with "# end lines=<n>": a reply cut short is refused.
std::string ModelText()
{
    if (g_filledAt != g_frames) // (the verbs run before HUD 2's update: the count is still the last frame's)
        return "no frame drawn from the model: hud_style 2 first (docked: a page open)";
    h2::Model model = g_coreModel;
    h2pics::Note(model);
    const std::string body = h2text::Write(model);
    size_t lines = 0;
    for (char ch : body)
        lines += ch == '\n';
    char head[160];
    snprintf(head, sizeof head, "# h2 model: the game's frame (scene %d, mode %s, flying %d), h2_text.h's format\n", model.given.scene,
             gamemode::Name(g_mode), g_reticle.flying ? 1 : 0);
    return head + body + "# end lines=" + std::to_string(lines) + "\n";
}

// (the next world gives the same ids to other objects, and what was lost, warned of or said belongs to the flight it was in)
void CoreForget(bool load)
{
    g_coreArrivals = h2::Arrivals(), g_coreNames.clear(), g_coreRows.rows.clear(), g_foot = {};
    h2gamefin::FlightOver(g_coreFin);
    h2head::Forget();
    h2game::Forget(true); // (HUD 2's rules' carries: each warning's start too)
    if (load)
        h2game::FlightLoaded(), g_coreFin = h2gamefin::Carry(), talk::Clear(talk::box); // (what others wrote waits on: h2_chatfeed.h forgets it by the session)
    g_filledAt = 0, g_hidden = false;
}
} // namespace hud2
