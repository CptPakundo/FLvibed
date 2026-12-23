// PX4's flight panels' facts for one frame (docs\design\hud2_presets.md 3: the target card with K1, the enemy list, the
// weapons box with its consumables, the crosshair's tags, the target bracket and the edge arrow): what the panels show, as
// plain values, and the few reads of the frame they were made from (Reads). Nothing fills or draws it any more: it is the
// form the old frame's records hold these facts in (hud2_state_io.h, the bench's replay). No pointer: `Fields` lists
// every member once, so it is written and read as the state record's structs are (hud2_state_io.h; their pins there).
// Distances in metres, shares 0..1 (under 0 unknown), times in seconds; the words as the game gives them (formatting and
// shortening are the view's).
//
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "game/surfacerange.h"

#include <cstdint>
#include <string>
#include <vector>

namespace px4model
{
// A key chip: the pad glyph (glyphs::Id; glyphs::COUNT none) or the keyboard's key name, as hud2::Prompt holds them.
struct Key
{
    int btn = -1; // glyphs::Id, -1 none
    bool hold = false;
    std::wstring key;
    std::wstring label;
};

// One row of the enemy list: a ship of the threat facts (threatmodel::Threat; never a missile or a solar).
struct Row
{
    uint32_t id = 0;
    std::wstring name;     // as the game names it (hudinfo::DisplayName); "" unread
    bool rangeOk = false;  // its surface range was read this frame (Reads::ranges); else no range is shown
    float range = 0;       // to its surface (m; core\game\surfacerange.h, the one reader's), never under 0
    bool hostile = false;  // its attitude to the player was read and is hostile (else a ship listed by a deed: it fired)
    bool held = false;     // it is the player's target (the card's)
    bool firing = false;   // firing at us, hit or not: Threat::firingAt (held 1 s), rounds arriving, near misses
    bool hitting = false;  // its hits on us, held kHitHoldSec after the last (Threat::hits, hitShield / hitHull > 0)
    int missiles = 0;      // its missiles homing on us now
    bool closingOk = false;
    float closing = 0;     // m/s toward us (+ closing), when closingOk (its surface range's, as range)
    float reach = 0;       // ITS gun reach (m; how far its rounds come), 0 unread
    uint32_t order = 0;    // its arrival's number this flight (Carry): the higher, the newer (rows are newest first)
};

// The target card.
struct Card
{
    bool on = false;   // a target
    uint32_t id = 0;
    std::wstring name, cls, faction;
    int attitude = 0;  // 0 neutral (or unread), 1 hostile, 2 friendly (hud2::Model tAtt)
    int level = -1;    // -1 none (not a ship, or unread)
    bool bars = false; // shield and hull bars stand (a ship, or a damaged object)
    float shield = -1, hull = -1;
};

// K1 (hud2_presets.md 3.3): the target's range on a line with OUR gun reach marked, a bar to where it is in 3 s.
struct K1
{
    bool on = false;      // a target and its surface range read this frame (Reads::ranges)
    float range = 0;      // to its surface (m; core\game\surfacerange.h, the one reader's: HUD 2's card and rows read the same)
    bool closingOk = false;
    float closing = 0;    // m/s, + closing (that range's rate: the two objects' velocities)
    float trend = 0;      // the range in kTrendSec: range - kTrendSec x closing (unclamped: the view clamps to its line)
    float ourReach = 0;   // OUR guns' reach (m; space::GunReach of the player), 0 unread
    float theirReach = 0; // the target's own reach (m; its threat's), 0 unread or not listed: never on K1's line as ours
};

// The target bracket (on the screen) and HUD 2's edge arrow (the target off the camera): one target, one or the other.
struct Bracket
{
    bool on = false;
    float x = 0, y = 0, r = 0; // its centre and radius on the screen (px; hud2::Model tMark)
};
struct Arrow
{
    bool on = false;
    float ang = 0; // its screen bearing from the camera's axis (degrees, 0 = right, clockwise)
};

// The weapons box and the crosshair's tags.
struct Weapons
{
    std::wstring groups[3]; // each row's guns ("Justice Mk I x2 . ...", the times and middle dot signs), as HUD 2's loadout
    int groupNum[3] = {1, 2, 3};
    int nGroups = 0;
    int active = -1;          // the active group's row, -1 none
    bool realGroups = false;  // the rows are the game's weapon groups (else "all guns")
    std::wstring ungrouped;   // guns in no group
    std::wstring launcher;    // the missile launchers' munition, "" none
    int ammo = -1;
    bool launcherRead = false; // the launchers' refire timers were read this frame (Reads)
    bool launcherReady = false; // a missile launcher has rounds and its refire has run out
    float launcherReload = 0;   // the most-loaded launcher's refire, 0..1 (1 ready)
    std::wstring torpedo;     // the torpedo hardpoints' launcher, "" none
    int torpedoAmmo = -1;
    bool torpedoReady = false;
    bool locked = false;      // the missile lock is on the target
    // "<ITEM> LOST" (hud2_presets.md 3.1): no reader yet - how the game removes destroyed equipment is not a known game fact
    // (px4live report, NOT VERIFIED); empty until one exists
    std::wstring lost;
};

// The D-pad cross / K&M row: what is aboard (-1 unknown).
struct Supplies
{
    int nano = -1, batt = -1, cm = -1, mines = -1;
};

// The keys the panels name.
struct Keys
{
    Key fire, launch, targets; // RT / RB / LB on the pad (hud2::Model fireBtn, launchBtn, threatsBtn)
    Key torpedo;               // the torpedo row's (hud2::Model torpedoBtn; the keyboard's key or the pad's HOLD, which
                               // HUD 2's row text carries in front of the name: px4_fill.cpp takes it out)
    Key slots[4];              // nanobots, batteries, countermeasures, mines
};

// What the panels' situation colour is chosen from (README_r10 3; the precedence rule is the view's, not decided here).
struct Situation
{
    bool combat = false;     // hostiles near (hud2::Model fight)
    bool autopilot = false;  // hud2::Model ap
    int cruise = 0;          // 0 off, 1 charging, 2 cruising
    int missiles = 0;        // homing on us
    bool tail = false;       // a ship on our tail
    bool shieldDown = false; // a failed shield rebuilds
    bool hit = false;        // a fall of our shield or hull this frame that was a hit (reticlemodel::Hit reported)
};

struct Model
{
    bool flying = false; // HUD 2's flight frame stands (threatmodel::Model flying); else everything is at rest
    double t = 0;        // the frame's clock (Reads::now)
    Card card;
    K1 k1;
    Bracket bracket;
    Arrow arrow;
    // the enemy list: every ship of the threat facts, newest arrival first (hud2_presets.md 3.2 A1), none cut (the crowd
    // rule, S1, is the view's). The held target is a row while it is a listed ship; a target outside the list (a neutral,
    // a hostile beyond the list's 5 km or the scanner's range) has none: the card stands for it
    std::vector<Row> rows;
    int held = -1;     // the held row's index, -1 none
    int hostiles = 0;  // the header's count: hostile ships near enough for the targeting press (hud2::Model enemies,
                       // aim::NearbyEnemy), a rule of its own: it differs from the rows' count
    // "Selected" (the list's cursor, the stress scene's row 2): no source - the target picker's cursor is a design
    // question (presets.h TargetPicker, phase D); -1 until it is decided
    int selected = -1;
    Weapons weapons;
    Supplies supplies;
    Keys keys;
    Situation situation;
};

// The frame's reads the models above do not hold (in a state record: DrawIn::px4).
struct Name
{
    uint32_t id = 0;
    std::wstring name;
};
struct Reads
{
    double now = 0;        // the frame's clock (s; flclock::WallSec): the filler's holds and arrivals
    // the frame's surface ranges by id (the target's and the listed ships': hudinfo::SurfaceRange, the one reader, read once in
    // Render by hud2_data.cpp Ranges, which also sets HUD 2's own range texts from them)
    std::vector<surfacerange::Range> ranges;
    float ourReach = 0;    // the player's gun reach (m; space::GunReach Reach()), 0 unread
    // the missile launchers' refire state (space::PlayerWeapons: homing, not on a torpedo hardpoint, no cruise disruptor)
    bool launcherRead = false;
    bool launcherReady = false;
    float launcherReload = 0;
    bool torpedoReady = false; // the same for the torpedo hardpoints' launchers (no cruise disruptor)
    std::vector<Name> names;   // the listed ships' names (hudinfo::DisplayName), by id
};

// What the filler carries from frame to frame (the caller's; the game's: hud2::FrameState::px4): the list's arrivals.
struct Seen
{
    uint32_t id = 0;
    uint32_t order = 0; // its arrival's number (1 the first this flight)
    double last = 0;    // the last frame it was listed
    double hitAt = -1;  // its last hit on us, -1 none
};
struct Carry
{
    bool primed = false; // a frame was seen
    double at = 0;       // its clock
    uint32_t next = 0;   // the last arrival's number
    std::vector<Seen> seen;
};

template <class V> void Fields(V& v, Key& x) { v("btn", x.btn), v("hold", x.hold), v("key", x.key), v("label", x.label); }
template <class V> void Fields(V& v, Row& x)
{
    v("id", x.id), v("name", x.name), v("range_ok", x.rangeOk), v("range", x.range), v("hostile", x.hostile), v("held", x.held), v("firing", x.firing),
        v("hitting", x.hitting), v("missiles", x.missiles), v("closing_ok", x.closingOk), v("closing", x.closing),
        v("reach", x.reach), v("order", x.order);
}
template <class V> void Fields(V& v, Card& x)
{
    v("on", x.on), v("id", x.id), v("name", x.name), v("cls", x.cls), v("faction", x.faction), v("attitude", x.attitude),
        v("level", x.level), v("bars", x.bars), v("shield", x.shield), v("hull", x.hull);
}
template <class V> void Fields(V& v, K1& x)
{
    v("on", x.on), v("range", x.range), v("closing_ok", x.closingOk), v("closing", x.closing), v("trend", x.trend),
        v("our_reach", x.ourReach), v("their_reach", x.theirReach);
}
template <class V> void Fields(V& v, Bracket& x) { v("on", x.on), v("x", x.x), v("y", x.y), v("r", x.r); }
template <class V> void Fields(V& v, Arrow& x) { v("on", x.on), v("ang", x.ang); }
template <class V> void Fields(V& v, Weapons& x)
{
    v("groups", x.groups), v("group_num", x.groupNum), v("n_groups", x.nGroups), v("active", x.active),
        v("real_groups", x.realGroups), v("ungrouped", x.ungrouped), v("launcher", x.launcher), v("ammo", x.ammo),
        v("launcher_read", x.launcherRead), v("launcher_ready", x.launcherReady), v("launcher_reload", x.launcherReload),
        v("torpedo", x.torpedo), v("torpedo_ammo", x.torpedoAmmo), v("torpedo_ready", x.torpedoReady), v("locked", x.locked),
        v("lost", x.lost);
}
template <class V> void Fields(V& v, Supplies& x) { v("nano", x.nano), v("batt", x.batt), v("cm", x.cm), v("mines", x.mines); }
template <class V> void Fields(V& v, Keys& x)
{
    v("fire", x.fire), v("launch", x.launch), v("targets", x.targets), v("torpedo", x.torpedo), v("slots", x.slots);
}
template <class V> void Fields(V& v, Situation& x)
{
    v("combat", x.combat), v("autopilot", x.autopilot), v("cruise", x.cruise), v("missiles", x.missiles), v("tail", x.tail),
        v("shield_down", x.shieldDown), v("hit", x.hit);
}
template <class V> void Fields(V& v, Model& x)
{
    v("flying", x.flying), v("t", x.t), v("card", x.card), v("k1", x.k1), v("bracket", x.bracket), v("arrow", x.arrow),
        v("rows", x.rows), v("held", x.held), v("hostiles", x.hostiles), v("selected", x.selected), v("weapons", x.weapons),
        v("supplies", x.supplies), v("keys", x.keys), v("situation", x.situation);
}
template <class V> void Fields(V& v, Name& x) { v("id", x.id), v("name", x.name); }
template <class V> void Fields(V& v, Reads& x)
{
    v("now", x.now), v("ranges", x.ranges), v("our_reach", x.ourReach), v("launcher_read", x.launcherRead), v("launcher_ready", x.launcherReady),
        v("launcher_reload", x.launcherReload), v("torpedo_ready", x.torpedoReady), v("names", x.names);
}
template <class V> void Fields(V& v, Seen& x) { v("id", x.id), v("order", x.order), v("last", x.last), v("hit_at", x.hitAt); }
template <class V> void Fields(V& v, Carry& x) { v("primed", x.primed), v("at", x.at), v("next", x.next), v("seen", x.seen); }
} // namespace px4model
