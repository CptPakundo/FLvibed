// The holographic reticle's facts for one frame (GitHub 86): the plain values the arch's builder
// (modules\hud\src\reticle_view.h) draws from, the same for any HUD that wants them. Most are what HUD 2's Model already
// reads (hud2_data.cpp), copied in its frame; the rest are read once a frame by reticle_screen.cpp (the guns' and
// launchers' timers, the droppers, the engine and thruster mounted); reticle_rules.h turns the two into this model and
// its events. No pointer, so it can be written down as it stands: `Fields` below lists every member once (the state
// writer and reader of modules\hud\src\hud2_state_io.h use it, and its pin there fails the build when a member changes
// and the list does not).
#pragma once
#include <cstdint>

namespace reticlemodel
{
constexpr int kMaxGuns = 16;      // space::PlayerWeapons reads at most 16 guns and gun-class launchers
constexpr int kMaxLaunchers = 16; // the gun-class launchers among them, then up to 4 mine and 4 countermeasure droppers
constexpr int kMaxWeapons = kMaxGuns + 8; // the look key's weapons: the guns and launchers, then the droppers

// What a launcher launches (the look resolver's launcher kinds, reticle_look.h Launcher).
enum class Kind : int
{
    Launcher = 0,       // a gun-class launcher that draws no weapon energy: missiles, torpedoes, a cruise disruptor
    Mine = 1,           // a mine dropper (EquipmentClass Mine)
    Countermeasure = 2, // a countermeasure dropper (EquipmentClass CM)
};

// A gun that draws weapon energy, as its own timer says (Common.dll CELauncher: the time since its last shot counts up
// every update and goes to 0 at a shot; Freelancer-Decomp common_celauncher.cpp:160-164, 239).
struct Gun
{
    uint32_t arch = 0;  // its archetype id (the nickname's hash)
    int sub = 0;        // its sub-object id on the ship (two guns of one kind are two entries)
    float draw = 0;     // weapon energy a second while it fires (power_usage / refire_delay)
    bool active = false; // mounted and powered (CEquip isActive)
    bool firing = false; // it shot within its refire delay (the timer stands under it)
    bool shot = false;   // it shot this frame (its timer went back): one per shot, at the game's own rate
};

// A launcher that takes no weapon energy (Kind), as its timer says; its rounds as the game counts them (the cargo stack
// it draws from: two launchers of one munition share it, so a fall says nothing of which one launched).
struct Launcher
{
    uint32_t arch = 0;
    int sub = 0;
    Kind kind = Kind::Launcher;
    int ammo = -1;         // rounds left, -1 unknown
    bool launched = false; // it launched this frame (its timer went back)
};

// A fall of the shield or the hull in this frame. One per meter per frame: the game changes a value at most once a
// frame, so every hit the game applies is in exactly one of these (several rounds landing in one frame are one fall,
// `reports` counts the game's hit reports with it).
struct Hit
{
    int band = 0;        // 0 the shield, 1 the hull
    float loss = 0;      // the fall, a share of the meter (0..1)
    float points = 0;    // the same in hit points (the look's tier is chosen by them: reticle_look.h Band::Tier)
    bool reported = false; // a game hit report came this frame or in the 0.5 s before (else a drain: a zone, a fuse);
                           // in a damaging zone the hull's fall is a hit only with the shield down and a report no
                           // earlier fall took (reticle_rules.h)
    float side = 0;      // where the last such report came from: -1 the ship's left .. 1 its right, 0 none
};

// A shield battery or a nanobot used (the plan's D2a, 28 Nov 2026): the meter's rise paired with a fall in the count
// aboard (reticle_rules.h). The event lands on the frame the pair completes: the rise's frame, or the count's fall up to
// kUseWindow later; `from` / `to` are the meter's values over the rise (0..1), not this frame's.
struct Use
{
    int kind = 0;   // 0 a shield battery (the shield rose), 1 a nanobot (the hull rose)
    float from = 0; // the meter before the rise
    float to = 0;   // the meter after it (the last rise frame before the pair completed)
};

// What the looks are resolved for (reticle_look.h Key): the flown ship and its mounted equipment.
struct Key
{
    uint32_t ship = 0, shield = 0, engine = 0, thruster = 0;
    uint32_t weapons[kMaxWeapons] = {}; // the guns and launchers in the ship's order, then the mine and countermeasure droppers
    int nWeapons = 0;
};

struct Model
{
    bool flying = false;   // HUD 2 stands in space with no menu or letterbox over it (else every value below is unknown)
    float hull = -1;       // 0..1; under 0 unknown: nothing is drawn (no ship read: fails closed)
    float shield = -1;     // 0..1; under 0 no shield mounted or unknown: the shield band and its number are left out, the
                           // rest of the arch draws
    bool shieldUp = true;  // false while a failed shield rebuilds (its value climbs while it is offline: shown as empty)
    float power = -1;      // the weapon energy, 0..1; under 0 unknown
    float speed = -1;      // the speed as HUD 2 shows it; under 0 unknown: no number
    float throttle = 0;    // -1..1 (the game's throttle)
    bool kill = false;     // the engine is killed
    bool reverse = false;  // the throttle is in reverse
    bool burner = false;   // the afterburner fires
    float boost = -1;      // the afterburner's fuel left, 0..1; under 0 unknown
    int cruise = 0;        // 0 off, 1 charging, 2 cruising
    float charge = 0;      // the cruise charge, 0..1
    float chargeLeft = 0;  // seconds left of the charge
    float cruiseWait = 0;  // what is left of a disruption's wait, 1..0
    int missiles = 0;      // missiles homing on the player
    bool tail = false;     // a ship on the player's tail (the game's TrailAlert)
    float hullMax = 0, shieldMax = 0; // hit points at full (0 unknown / none mounted): a hit's share in points
    Key key;
    bool mountsRead = false; // the guns, launchers and droppers were read this frame (false: those below are empty and
                             // the key's weapons, engine and thruster unknown)
    Gun guns[kMaxGuns];
    int nGuns = 0;
    Launcher launchers[kMaxLaunchers];
    int nLaunchers = 0;
    Hit hits[2]; // this frame's falls (the shield's first)
    int nHits = 0;
    int reports = 0; // the game's hit reports this frame (its damage indicator's inputs; not every one is damage)
    int batteries = -1, nanobots = -1; // shield batteries and nanobots aboard (ai::Self), -1 unknown
    Use uses[2]; // this frame's uses (at most one of each kind: the battery's first)
    int nUses = 0;
};

// Every member once, in order: v(name, member) (modules\hud\src\hud2_state_io.h's writer, reader and layout check).
template <class V> void Fields(V& v, Gun& x)
{
    v("arch", x.arch), v("sub", x.sub), v("draw", x.draw), v("active", x.active), v("firing", x.firing), v("shot", x.shot);
}
template <class V> void Fields(V& v, Launcher& x)
{
    v("arch", x.arch), v("sub", x.sub), v("kind", x.kind), v("ammo", x.ammo), v("launched", x.launched);
}
template <class V> void Fields(V& v, Hit& x)
{
    v("band", x.band), v("loss", x.loss), v("points", x.points), v("reported", x.reported), v("side", x.side);
}
template <class V> void Fields(V& v, Use& x) { v("kind", x.kind), v("from", x.from), v("to", x.to); }
template <class V> void Fields(V& v, Key& x)
{
    v("ship", x.ship), v("shield", x.shield), v("engine", x.engine), v("thruster", x.thruster), v("weapons", x.weapons),
        v("n_weapons", x.nWeapons);
}
template <class V> void Fields(V& v, Model& x)
{
    v("flying", x.flying), v("hull", x.hull), v("shield", x.shield), v("shield_up", x.shieldUp), v("power", x.power),
        v("speed", x.speed), v("throttle", x.throttle), v("kill", x.kill), v("reverse", x.reverse), v("burner", x.burner),
        v("boost", x.boost), v("cruise", x.cruise), v("charge", x.charge), v("charge_left", x.chargeLeft),
        v("cruise_wait", x.cruiseWait), v("missiles", x.missiles), v("tail", x.tail), v("hull_max", x.hullMax),
        v("shield_max", x.shieldMax), v("key", x.key), v("mounts_read", x.mountsRead), v("guns", x.guns),
        v("n_guns", x.nGuns), v("launchers", x.launchers), v("n_launchers", x.nLaunchers), v("hits", x.hits),
        v("n_hits", x.nHits), v("reports", x.reports), v("batteries", x.batteries), v("nanobots", x.nanobots),
        v("uses", x.uses), v("n_uses", x.nUses);
}
} // namespace reticlemodel
